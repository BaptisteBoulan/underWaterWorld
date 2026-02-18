#version 430 core

layout (local_size_x = 8, local_size_y = 4, local_size_z = 1) in;

layout (rgba32f, binding = 0) uniform image2D screen;

layout (std430, binding = 1) readonly buffer TriangleBuffer     { ivec4 triangles[]; };
layout (std430, binding = 2) readonly buffer PositionBuffer     { vec4 positions[]; };
layout (std430, binding = 3) readonly buffer AlbedoBuffer       { vec4 albedos[]; };
layout (std430, binding = 4) readonly buffer SpecularBuffer     { vec4 speculars[]; };

layout (std430, binding = 5) readonly buffer GridCells          { ivec2 gridCells[]; };
layout (std430, binding = 6) readonly buffer GridTriangleIndices { int gridTriangleIndices[]; };

const float EPSILON = 0.001;
const float FAR = 10000.0;
const int MAX_BOUNCES = 3;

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

struct HitRecord {
    float t;
    vec3 normal;
    vec3 albedo;
    vec3 specular;
    int type; // 0: None, 1: Triangle, 2: Sea, 3: Light
};

uniform float FOV;
uniform vec3 forwards, up, right, camPos;
uniform GridParams gridParams;

// SEA SURFACE PARAMS

uniform float seaPlaneY = 40.0; // Your sea height
uniform float g = 9.81f;
uniform float windSpeed = 20.0f;
uniform float PI = 3.1415265f;
uniform float lambda_min = 0.5f;
uniform float lambda_max = 20.;
uniform int N = 24;
uniform float time;

LightSource light = LightSource(vec3(0, 100, 0), 5.0f, vec3(5000, 5000, 3000));

// SEA SURFACE

// --- PIERSON-MOSKOWITZ SPECTRUM ---
float PM_Spectrum(float k) {
    float alpha = 0.0081;
    float k_peak = g / (windSpeed * windSpeed);
    float omega_peak = sqrt(g * k_peak);
    
    return alpha * g * g / pow(k, 4.0) * exp(-1.25 * pow(k_peak / k, 2.0));
}

vec2 waveVector(int i) {
    float pseudoRandomValue = fract(sin(i * 12.9898) * 43758.5453);
    float randomTheta = (pseudoRandomValue * 3.14159 / 2.0) - PI / 4.0;
    return vec2(cos(randomTheta), sin(randomTheta));
}

float getWavelength(int i) {
    return lambda_min + (lambda_max - lambda_min) * pow(float(i) / float(N-1), 4.0);
}

float getK(int i) {
    return 2.0 * PI / getWavelength(i);
}

vec2 getKvector(int i) {
    return getK(i) * waveVector(i);
}

float getAmplitude(int i) {
    return sqrt(PM_Spectrum(getK(i))) / float(N)* 1.0;
}

// --- WAVE GENERATION ---
vec3 seaLevel(vec2 p, float t) {
    vec3 displacement = vec3(0.0);
    
    for (int i = 0; i < N; i++) {
        float wavelength = getWavelength(i);
        vec2 waveDir = waveVector(i);
        float k = getK(i);
        float omega = sqrt(g * k);
        float amplitude = getAmplitude(i);
        
        float phase = dot(waveDir, p) * k - omega * t;
        
        float verticalDisplacement = amplitude * cos(phase);
        vec2 horizontalDisplacement = amplitude * sin(phase) * waveDir;
        displacement += vec3(horizontalDisplacement.x, verticalDisplacement, horizontalDisplacement.y);
    }

    return displacement;
}

bool intersectSeaPlane(vec3 ro, vec3 rd, float seaHeight, out float t) {
    // Standard ray-plane intersection: t = (height - rayOrigin.y) / rayDirection.y
    t = (seaHeight - ro.y) / rd.y;
    return t > EPSILON;
}

vec3 getSeaNormal(vec2 p, float t, float epsilon) {
    // Sample height (y-displacement) at three points
    float h = seaLevel(p, t).y;
    float hRight = seaLevel(p + vec2(epsilon, 0.0), t).y;
    float hForward = seaLevel(p + vec2(0.0, epsilon), t).y;
    
    // Construct the tangent vectors and cross them, 
    // or use the gradient shortcut:
    vec3 normal = normalize(vec3(h - hRight, epsilon, h - hForward));
    return normal;
}



// ACTUAL RAY TRACING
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

// Updated to return HitRecord for the grid traversal
HitRecord intersectScene(vec3 ro, vec3 rd) {
    HitRecord hit;
    hit.t = FAR;
    hit.type = 0;

    // 1. Check Light Intersection
    float tL;
    if (intersectLight(ro, rd, tL)) {
        hit.t = tL;
        hit.type = 3;
    }

    // 2. Check Grid/Triangle Intersection
    float tMinBox, tMaxBox;
    if (intersectBox(ro, rd, gridParams.min, gridParams.max, tMinBox, tMaxBox)) {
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

        for(int i = 0; i < 64; i++) {
            if (any(lessThan(cell, ivec3(0))) || any(greaterThanEqual(cell, gridParams.resolution))) break;
            int cellIdx = cell.x + gridParams.resolution.x * (cell.y + gridParams.resolution.y * cell.z);
            ivec2 cellData = gridCells[cellIdx];
            
            for (int j = 0; j < cellData.y; j++) {
                int triIdx = gridTriangleIndices[cellData.x + j];
                float t; vec3 n;
                Triangle tri = getTriangle(triIdx);
                if (intersectTriangle(tri, ro, rd, t, n)) {
                    if (t < hit.t) {
                        hit.t = t;
                        hit.normal = n;
                        hit.albedo = tri.albedo;
                        hit.specular = tri.specular;
                        hit.type = 1;
                    }
                }
            }
            float tNext = min(min(tMax_v.x, tMax_v.y), tMax_v.z);
            if (hit.type == 1 && hit.t < tNext) break;
            if (tNext > tMaxBox) break;

            if (tMax_v.x < tMax_v.y) {
                if (tMax_v.x < tMax_v.z) { cell.x += step.x; tMax_v.x += tDelta.x; }
                else { cell.z += step.z; tMax_v.z += tDelta.z; }
            } else {
                if (tMax_v.y < tMax_v.z) { cell.y += step.y; tMax_v.y += tDelta.y; }
                else { cell.z += step.z; tMax_v.z += tDelta.z; }
            }
        }
    }

    // 3. Check Sea Intersection
    float tSea;
    if (intersectSeaPlane(ro, rd, seaPlaneY, tSea)) {
        if (tSea < hit.t) {
            hit.t = tSea;
            hit.type = 2;
            hit.normal = getSeaNormal((ro + rd * tSea).xz, time, 0.01);
        }
    }

    return hit;
}

void main() {
    ivec2 pix = ivec2(gl_GlobalInvocationID.xy);
    ivec2 size = imageSize(screen);
    if (pix.x >= size.x || pix.y >= size.y) return;

    vec2 uv = (vec2(pix) + 0.5) / vec2(size) * 2.0 - 1.0;
    uv.x *= float(size.x) / float(size.y);

    // Initial Ray setup
    vec3 rayOrigin = camPos;
    vec3 rayDir = normalize(uv.x * tan(FOV * 0.5) * right + uv.y * tan(FOV * 0.5) * up + forwards);
    
    vec3 accumulatedColor = vec3(0.0);
    vec3 throughput = vec3(1.0);
    float underwaterDist = 0.0;

    for (int bounce = 0; bounce < MAX_BOUNCES; bounce++) {
        HitRecord hit = intersectScene(rayOrigin, rayDir);

        if (rayOrigin.y < seaPlaneY - EPSILON || (rayOrigin.y < seaPlaneY + EPSILON && rayDir.y < 0)) {
            underwaterDist += (hit.t == FAR) ? 500.0 : hit.t; 
        }

        if (hit.type == 0) {
            // Hit Sky
            vec3 skyColor = vec3(0.2, 0.3, 0.7) * (rayDir.y * 0.5 + 0.5);
            accumulatedColor += skyColor * throughput;
            break;
        }
        
        if (hit.type == 3) {
            // Hit Light Source directly
            accumulatedColor += light.emission / (hit.t * hit.t) * throughput;
            break;
        }

        vec3 hitPos = rayOrigin + rayDir * hit.t;

        if (hit.type == 1) { 
            // --- TRIANGLE HIT ---
            // Calculate direct lighting
            vec3 lightDir = light.origin - hitPos;
            float dist = length(lightDir);
            lightDir /= dist;

            if (!inShadow(hitPos + hit.normal * EPSILON, lightDir, dist)) {
                float NdotL = max(0.0, dot(hit.normal, lightDir));
                vec3 diffuse = hit.albedo * NdotL;
                
                vec3 halfVec = normalize(lightDir - rayDir);
                float NdotH = max(0.0, dot(hit.normal, halfVec));
                vec3 spec = hit.specular * pow(NdotH, 64.0);
                
                accumulatedColor += (diffuse + spec) * (light.emission / (dist * dist)) * throughput;
            }
            float ambiant = max(0.0f, 0.1f - (seaPlaneY - hitPos.y) / 1000.0f);
            accumulatedColor += ambiant * (light.emission / (dist * dist)) * throughput;
            
            // If triangle is mirror-like, update ray and continue. Otherwise, stop.
            if (length(hit.specular) > 0.1) {
                throughput *= hit.specular;
                rayDir = reflect(rayDir, hit.normal);
                rayOrigin = hitPos + hit.normal * EPSILON;
            } else {
                break; 
            }
        } 
        else if (hit.type == 2) {
            // --- SEA SURFACE HIT ---
            vec3 n = hit.normal;
            float cosTheta = dot(rayDir, n);
            
            // Refractive indices (Air: 1.0, Water: 1.33)
            float ni = 1.0;
            float nt = 1.33;
            
            if (cosTheta > 0.0) { // Ray is inside the water hitting the surface from below
                n = -n;
                float temp = ni; ni = nt; nt = temp;
            } else {
                cosTheta = -cosTheta;
            }

            float eta = ni / nt;
            
            // 1. Calculate Fresnel Reflection Coefficient (Schlick's Approximation)
            float r0 = (ni - nt) / (ni + nt);
            r0 = r0 * r0;
            float fresnel = r0 + (1.0 - r0) * pow(1.0 - cosTheta, 5.0);

            // 2. Direct Lighting (Reflection of the Light Source)
            vec3 reflectDir = reflect(rayDir, n);
            vec3 lightDir = normalize(light.origin - hitPos);
            float dist = length(light.origin - hitPos);
            
            // Simple Specular Highlight from the light source
            float spec = pow(max(0.0, dot(reflectDir, lightDir)), 128.0);
            accumulatedColor += (light.emission / (dist * dist)) * spec * fresnel * throughput;

            // 3. Update Ray for Refraction (The "Second Ray")
            vec3 refractDir = refract(rayDir, n, eta);

            if (length(refractDir) < 0.001) {
                // Total Internal Reflection
                rayDir = reflectDir;
                rayOrigin = hitPos + n * EPSILON;
            } else {
                // Refract through the surface
                rayDir = refractDir;
                rayOrigin = hitPos - n * EPSILON;
                
                // Dim the throughput based on how much light was reflected
                throughput *= (1.0 - fresnel);
            }
            throughput *= vec3(0.4, 0.7, 1.0);
        }
    }

    vec3 absorption = vec3(0.02, 0.008, 0.002); 
    vec3 extinction = exp(-absorption * underwaterDist);
    
    // Apply the tint to the final color
    accumulatedColor *= extinction;

    // Optional: Add a base "ambient" underwater blue so it's not pitch black
    if (underwaterDist > 0.0) {
        vec3 waterColor = vec3(0.0, 0.2, 0.4);
        float fogFactor = 1.0 - exp(-0.015 * underwaterDist);
        accumulatedColor = mix(accumulatedColor, waterColor, fogFactor);
    }

    imageStore(screen, pix, vec4(accumulatedColor, 1.0));
}
