#version 430 core

layout (local_size_x = 8, local_size_y = 4, local_size_z = 1) in;

layout (rgba32f, binding = 0) uniform image2D screen;

layout (std430, binding = 1) readonly buffer TriangleBuffer     { ivec4 triangles[]; };
layout (std430, binding = 2) readonly buffer PositionBuffer     { vec4 positions[]; };
layout (std430, binding = 3) readonly buffer AlbedoBuffer       { vec4 albedos[]; };
layout (std430, binding = 4) readonly buffer SpecularBuffer     { vec4 speculars[]; };

layout (std430, binding = 5) readonly buffer GridCells          { ivec2 gridCells[]; };
layout (std430, binding = 6) readonly buffer GridTriangleIndices { int gridTriangleIndices[]; };

uniform int NUM_TRIANGLES;
const float EPSILON = 0.001;
const float FAR = 10000.0;

struct LightSource {
    vec3 origin;
    float radius;
    vec3 emission;
};

struct Triangle {
    vec3 a, b, c;
    vec3 albedo;
    vec3 specular;
};

struct GridParams {
    vec3 min;
    vec3 max;
    ivec3 resolution;
};

uniform float FOV;
uniform vec3 forwards, up, right, camPos;
uniform GridParams gridParams;

LightSource light = LightSource(vec3(0, 100, 0), 0.5, vec3(10000.0));

Triangle getTriangle(int i) {
    ivec3 idx = triangles[i].xyz;
    Triangle tri;
    tri.a = positions[idx.x].xyz;
    tri.b = positions[idx.y].xyz;
    tri.c = positions[idx.z].xyz;
    tri.albedo   = albedos[i].xyz;
    tri.specular = speculars[i].xyz;
    return tri;
}

bool intersectBox(vec3 ro, vec3 rd, vec3 boxMin, vec3 boxMax, out float tMin, out float tMax) {
    vec3 invRd = 1.0 / rd;
    vec3 t0 = (boxMin - ro) * invRd;
    vec3 t1 = (boxMax - ro) * invRd;
    vec3 tmin_v = min(t0, t1);
    vec3 tmax_v = max(t0, t1);
    tMin = max(max(tmin_v.x, tmin_v.y), tmin_v.z);
    tMax = min(min(tmax_v.x, tmax_v.y), tmax_v.z);
    return tMax > max(tMin, 0.0);
}

bool intersectLight(vec3 ro, vec3 rd, out float t) {
    vec3 oc = ro - light.origin;
    float b = dot(oc, rd);
    float c = dot(oc, oc) - light.radius * light.radius;
    float h = b * b - c;
    if (h < 0.0) return false;
    t = -b - sqrt(h);
    return t > EPSILON;
}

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
    float tMinBox, tMaxBox;
    if (!intersectBox(ro, rd, gridParams.min, gridParams.max, tMinBox, tMaxBox)) return false;

    tMinBox = max(tMinBox, 0.0);
    tMaxBox = min(tMaxBox, max_t);
    if (tMinBox > tMaxBox) return false;

    vec3 cellSize = (gridParams.max - gridParams.min) / vec3(gridParams.resolution);
    vec3 p = ro + tMinBox * rd + rd * EPSILON;
    ivec3 cell = ivec3(clamp((p - gridParams.min) / cellSize, vec3(0.0), vec3(gridParams.resolution - 1)));
    
    ivec3 step = ivec3(sign(rd));
    vec3 tDelta = abs(cellSize / rd);
    
    vec3 nextBoundary = gridParams.min + vec3(cell + max(step, 0)) * cellSize;
    vec3 tMax_v = (nextBoundary - ro) / rd;
    
    if (abs(rd.x) < 0.0001) { tMax_v.x = FAR; tDelta.x = FAR; }
    if (abs(rd.y) < 0.0001) { tMax_v.y = FAR; tDelta.y = FAR; }
    if (abs(rd.z) < 0.0001) { tMax_v.z = FAR; tDelta.z = FAR; }

    for(int i = 0; i < 128; i++) { // Safety limit
        if (any(lessThan(cell, ivec3(0))) || any(greaterThanEqual(cell, gridParams.resolution))) break;

        int cellIdx = cell.x + gridParams.resolution.x * (cell.y + gridParams.resolution.y * cell.z);
        ivec2 cellData = gridCells[cellIdx];
        
        for (int j = 0; j < cellData.y; j++) {
            int triIdx = gridTriangleIndices[cellData.x + j];
            float t; vec3 n;
            if (intersectTriangle(getTriangle(triIdx), ro, rd, t, n) && t < max_t) return true;
        }
        
        float tNext = min(min(tMax_v.x, tMax_v.y), tMax_v.z);
        if (tNext > tMaxBox) break;

        if (tMax_v.x < tMax_v.y) {
            if (tMax_v.x < tMax_v.z) { cell.x += step.x; tMax_v.x += tDelta.x; }
            else { cell.z += step.z; tMax_v.z += tDelta.z; }
        } else {
            if (tMax_v.y < tMax_v.z) { cell.y += step.y; tMax_v.y += tDelta.y; }
            else { cell.z += step.z; tMax_v.z += tDelta.z; }
        }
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

    float tMinBox, tMaxBox;
    if (!intersectBox(ro, rd, gridParams.min, gridParams.max, tMinBox, tMaxBox)) {
        return vec3(0.2, 0.3, 0.7) * (rd.y * 0.5 + 0.5);
    }

    tMinBox = max(tMinBox, 0.0);
    vec3 cellSize = (gridParams.max - gridParams.min) / vec3(gridParams.resolution);
    vec3 p = ro + tMinBox * rd + rd * EPSILON;
    ivec3 cell = ivec3(clamp((p - gridParams.min) / cellSize, vec3(0.0), vec3(gridParams.resolution - 1)));
    
    ivec3 step = ivec3(sign(rd));
    vec3 tDelta = abs(cellSize / rd);
    
    vec3 nextBoundary = gridParams.min + vec3(cell + max(step, 0)) * cellSize;
    vec3 tMax_v = (nextBoundary - ro) / rd;
    
    if (abs(rd.x) < 0.0001) { tMax_v.x = FAR; tDelta.x = FAR; }
    if (abs(rd.y) < 0.0001) { tMax_v.y = FAR; tDelta.y = FAR; }
    if (abs(rd.z) < 0.0001) { tMax_v.z = FAR; tDelta.z = FAR; }

    for(int i = 0; i < 128; i++) { // Safety limit
        if (any(lessThan(cell, ivec3(0))) || any(greaterThanEqual(cell, gridParams.resolution))) break;

        int cellIdx = cell.x + gridParams.resolution.x * (cell.y + gridParams.resolution.y * cell.z);
        ivec2 cellData = gridCells[cellIdx];
        
        for (int j = 0; j < cellData.y; j++) {
            int triIdx = gridTriangleIndices[cellData.x + j];
            float t; vec3 n;
            Triangle tri = getTriangle(triIdx);
            if (intersectTriangle(tri, ro, rd, t, n)) {
                if (t < closestT) {
                    closestT = t;
                    hitIdx = triIdx;
                    hitNorm = n;
                }
            }
        }
        
        float tNext = min(min(tMax_v.x, tMax_v.y), tMax_v.z);
        if (hitIdx != -1 && closestT < tNext) break;
        if (tNext > tMaxBox) break;

        if (tMax_v.x < tMax_v.y) {
            if (tMax_v.x < tMax_v.z) { cell.x += step.x; tMax_v.x += tDelta.x; }
            else { cell.z += step.z; tMax_v.z += tDelta.z; }
        } else {
            if (tMax_v.y < tMax_v.z) { cell.y += step.y; tMax_v.y += tDelta.y; }
            else { cell.z += step.z; tMax_v.z += tDelta.z; }
        }
    }

    if (hitIdx == -1) return vec3(0.2, 0.3, 0.7) * (rd.y * 0.5 + 0.5);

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
