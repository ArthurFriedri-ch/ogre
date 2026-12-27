#version 430
layout(local_size_x = 64) in;

uniform float dt;
uniform uint  poolSize;
// affector params in a UBO, see below

void main()
{
    uint i = gl_GlobalInvocationID.x;
    if (i >= poolSize) return;

    GPUParticle p = particles[i];
    if (p.posAge.w <= 0.0) return;          // already dead

    p.posAge.w -= dt;
    if (p.posAge.w <= 0.0) {
        p.posAge.w = 0.0;
        uint slot = atomicAdd(freeCount, 1u);
        freeIdx[slot] = i;                  // push to free list
        particles[i] = p;
        return;
    }

    applyAffectors(p, dt);                  // generated/affector code
    p.posAge.xyz += p.dirTotalTTL.xyz * dt; // _applyMotion

    particles[i] = p;
    uint a = atomicAdd(aliveCount, 1u);
    aliveIdx[a] = i;
}