struct GPUParticle {
    vec4 posAge;      // xyz = position, w = timeToLive
    vec4 dirTotalTTL; // xyz = direction, w = totalTimeToLive
    vec4 colour;
    vec4 sizeRot;     // xy = size, z = rotation, w = rotationSpeed
};

layout(std430, binding = 0) buffer Particles   { GPUParticle particles[]; };
layout(std430, binding = 1) buffer FreeList    { uint freeCount; uint freeIdx[]; };
layout(std430, binding = 2) buffer AliveList   { uint aliveCount; uint aliveIdx[]; }; // for rendering