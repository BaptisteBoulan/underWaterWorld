#version 430 core

layout (local_size_x = 8, local_size_y = 4, local_size_z = 1) in;

layout (rgba32f, binding = 0) uniform image2D screen;

layout (std430, binding = 1) readonly buffer TriangleBuffer { ivec4 triangles[]; };
layout (std430, binding = 2) readonly buffer PositionBuffer { vec4 positions[]; };
layout (std430, binding = 3) readonly buffer AlbedoBuffer { vec4 albedos[]; };
layout (std430, binding = 4) readonly buffer SpecularBuffer { vec4 speculars[]; };

uniform int NUM_TRIANGLES; // Now a uniform int, not a constant
const float EPSILON = 0.001;
const float FAR = 10000.0;

struct LightSource {
    vec3 origin;
    float radius;
    vec3 emission;
};

// Internal struct for processing (not for buffer layout)
struct Triangle {
    vec3 a, b, c;
    vec3 albedo;
    vec3 specular;
};

uniform float FOV;
uniform vec3 forwards, up, right, camPos;

LightSource light = LightSource(vec3(-5.0, 4, 0), 0.5, vec3(30.0));

// --- Helper: Fetch Triangle Data ---
Triangle getTriangle(int i) {
    // 1. Get Indices
    ivec3 idx = triangles[i].xyz;

    // 2. Fetch Vertices based on indices
    Triangle tri;
    tri.a = positions[idx.x].xyz;
    tri.b = positions[idx.y].xyz;
    tri.c = positions[idx.z].xyz;

    // 3. Fetch Material Properties (per triangle)
    tri.albedo   = albedos[i].xyz;
    tri.specular = speculars[i].xyz;
    
    return tri;
}

// --- Basic Intersection Logic ---
// (Unchanged logic, just ensure intersects accept raw data or helper struct)

bool intersectLight(vec3 ro, vec3 rd, out float t) {
    vec3 oc = ro - light.origin;
    float b = dot(oc, rd);
    float c = dot(oc, oc) - light.radius * light.radius;
    float h = b * b - c;
    if (h < 0.0) return false;
    t = -b - sqrt(h);
    return t > EPSILON;
}

// Optimized intersection that takes points directly to avoid struct copy overhead if desired, 
// but for clarity we use the struct.
bool intersectTriangle(Triangle tri, vec3 ro, vec3 rd, out float t, out vec3 normal) {
    vec3 e1 = tri.b - tri.a;
    vec3 e2 = tri.c - tri.a;
    vec3 pvec = cross(rd, e2);
    float det = dot(e1, pvec);
    if (abs(det) < EPSILON) return false;

    float invDet = 1.0 / det;
    vec3 tvec = ro - tri.a;
    float u = dot(tvec, pvec) * invDet;
    if (u < 0.0 || u > 1.0) return false;

    vec3 qvec = cross(tvec, e1);
    float v = dot(rd, qvec) * invDet;
    if (v < 0.0 || (u + v) > 1.0) return false;

    t = dot(e2, qvec) * invDet;
    normal = normalize(cross(e1, e2));
    if (dot(normal, rd) > 0.0) normal = -normal;
    return t > EPSILON;
}

bool inShadow(vec3 ro, vec3 rd, float max_t) {
    for (int i = 0; i < NUM_TRIANGLES; i++) {
        float t; vec3 n;
        // Construct triangle on the fly
        Triangle tri = getTriangle(i);
        if (intersectTriangle(tri, ro, rd, t, n) && t < max_t) return true;
    }
    return false;
}

vec3 calculateLighting(vec3 hitPos, vec3 nHit, Triangle tri, vec3 viewDir) {
    vec3 lightDir = light.origin - hitPos;
    float distSq = dot(lightDir, lightDir);
    float dist = sqrt(distSq);
    lightDir /= dist;

    if (inShadow(hitPos + nHit * EPSILON, lightDir, dist)) return vec3(0.0);

    float NdotL = max(0.0, dot(nHit, lightDir));
    vec3 diffuse = tri.albedo * NdotL;

    vec3 halfVec = normalize(lightDir + viewDir);
    float NdotH = max(0.0, dot(nHit, halfVec));
    vec3 specular = tri.specular * pow(NdotH, 64.0);

    return (diffuse + specular) * (light.emission / distSq);
}

vec3 traceRay(vec3 ro, vec3 rd) {
    float closestT = FAR;
    int hitIdx = -1;
    vec3 hitNorm;

    float tL;
    if (intersectLight(ro, rd, tL) && tL < closestT) return light.emission;

    // --- Main Loop ---
    for (int i = 0; i < NUM_TRIANGLES; i++) {
        float t; vec3 n;
        Triangle tri = getTriangle(i); // Fetch from SSBO
        if (intersectTriangle(tri, ro, rd, t, n)) {
            if (t < closestT) {
                closestT = t;
                hitIdx = i;
                hitNorm = n;
            }
        }
    }

    if (hitIdx == -1) return vec3(0.2, 0.3, 0.7) * (rd.y * 0.5 + 0.5);

    // Fetch the hit triangle one last time for shading
    return calculateLighting(ro + rd * closestT, hitNorm, getTriangle(hitIdx), -rd);
}

void main() {
    ivec2 pix = ivec2(gl_GlobalInvocationID.xy);
    ivec2 size = imageSize(screen);
    if (pix.x >= size.x || pix.y >= size.y) return;

    vec2 uv = (vec2(pix) + 0.5) / vec2(size);
    uv = uv * 2.0 - 1.0;
    uv.x *= float(size.x) / float(size.y);

    vec3 rd = normalize(uv.x * tan(FOV * 0.5) * right + uv.y * tan(FOV * 0.5) * up + forwards);
    imageStore(screen, pix, vec4(traceRay(camPos, rd), 1.0));
}