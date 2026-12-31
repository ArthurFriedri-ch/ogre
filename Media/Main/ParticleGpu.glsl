// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.

// GPU simulation and drawing of particles. GL3PlusParticleGpuUpdater adds the #version directive and defines which
// of the programs below to build. It also refers to the uniforms by location.

struct Particle {
    vec4 posTTL; // w = time to live, negative if this slot is free
    vec4 direction;
    vec4 colour;
};

#if defined(PARTICLE_UPDATE) || defined(PARTICLE_EMIT)
layout(std430, binding = 0) buffer Particles { Particle particles[]; };
layout(local_size_x = 64) in;
#elif defined(PARTICLE_VERTEX)
layout(std430, binding = 0) readonly buffer Particles { Particle particles[]; };
#endif

#ifdef PARTICLE_UPDATE
layout(location = 0) uniform float dt;
layout(location = 1) uniform uint numAffectors;
// see AffectorGpuData: pairs of force and colourChange
layout(location = 2) uniform vec4 affectors[16];

void main()
{
    uint i = gl_GlobalInvocationID.x;
    if (i >= uint(particles.length()) || particles[i].posTTL.w < 0.0)
        return;

    Particle p = particles[i];
    if (p.posTTL.w < dt)
    {
        particles[i].posTTL.w = -1.0;
        return;
    }
    p.posTTL.w -= dt;

    for (uint a = 0u; a < numAffectors; a++)
    {
        vec4 force = affectors[2u * a];
        if (force.w != 0.0)
            p.direction.xyz += force.xyz * dt;
        else
            p.direction.xyz = 0.5 * (p.direction.xyz + force.xyz);

        p.colour = clamp(p.colour + affectors[2u * a + 1u] * dt, 0.0, 1.0);
    }

    p.posTTL.xyz += p.direction.xyz * dt;
    particles[i] = p;
}
#endif

#ifdef PARTICLE_EMIT
layout(location = 0) uniform float dt;
layout(location = 1) uniform uint count;
layout(location = 2) uniform uint firstSlot;
layout(location = 3) uniform uint seed;
// see EmitterGpuData: position, direction, up, colourStart, colourEnd, ttlSpeed
layout(location = 4) uniform vec4 emitter[6];

uint rngState;

// PCG hash, see https://www.reedbeta.com/blog/hash-functions-for-gpu-rendering/
uint hash(uint v)
{
    uint state = v * 747796405u + 2891336453u;
    uint word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
    return (word >> 22u) ^ word;
}

// uniform in [0; 1)
float unitRandom()
{
    rngState = hash(rngState);
    return float(rngState >> 8u) / 16777216.0;
}

// rotate v around the normalised axis
vec3 rotateAround(vec3 v, vec3 axis, float angle)
{
    float c = cos(angle);
    return v * c + cross(axis, v) * sin(angle) + axis * dot(axis, v) * (1.0 - c);
}

void main()
{
    uint i = gl_GlobalInvocationID.x;
    uint slot = (firstSlot + i) % uint(particles.length());
    if (i >= count || particles[slot].posTTL.w >= 0.0)
        return;

    rngState = hash(hash(seed) ^ i);

    vec3 dir = emitter[1].xyz;
    if (emitter[1].w > 0.0)
    {
        // uniformly distributed on the spherical cap
        float angle = acos(clamp(1.0 - emitter[1].w * unitRandom(), -1.0, 1.0));
        vec3 axis = rotateAround(emitter[2].xyz, dir, 6.28318530718 * unitRandom());
        dir = rotateAround(dir, axis, angle);
    }
    dir *= mix(emitter[5].z, emitter[5].w, unitRandom());

    // apply partial motion to evenly distribute the particles emitted in the same step
    vec3 pos = emitter[0].xyz + dir * (dt * float(i) / float(count));
    float ttl = mix(emitter[5].x, emitter[5].y, unitRandom());
    vec4 t = vec4(unitRandom(), unitRandom(), unitRandom(), unitRandom());

    particles[slot] = Particle(vec4(pos, ttl), vec4(dir, 0.0), clamp(mix(emitter[3], emitter[4], t), 0.0, 1.0));
}
#endif

#ifdef PARTICLE_VERTEX
layout(location = 0) uniform mat4 worldViewProj;
layout(location = 1) uniform vec3 right; // scaled by the particle size
layout(location = 2) uniform vec3 up;
layout(location = 3) uniform bool useVertexColour;
layout(location = 5) uniform bool orientedSelf; // 4 is used by the fragment shader

out vec4 vColour;
out vec2 vTexCoord;

void main()
{
    Particle p = particles[gl_InstanceID];
    // triangle strip: top left, bottom left, top right, bottom right
    vTexCoord = vec2(gl_VertexID >> 1, gl_VertexID & 1);
    vColour = useVertexColour ? p.colour : vec4(1.0);

    vec3 x = right;
    vec3 y = up;
    if (orientedSelf)
    {
        // y along the direction of movement, x perpendicular to that and the view direction
        vec3 dir = p.direction.xyz / max(length(p.direction.xyz), 1e-8);
        vec3 side = cross(cross(up, right), dir);
        x = side / max(length(side), 1e-8) * length(right);
        y = dir * length(up);
    }

    if (p.posTTL.w < 0.0)
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0); // outside of the view, for all vertices
    else
        gl_Position = worldViewProj *
                      vec4(p.posTTL.xyz + x * (vTexCoord.x - 0.5) + y * (0.5 - vTexCoord.y), 1.0);
}
#endif

#ifdef PARTICLE_FRAGMENT
layout(location = 4) uniform bool useTexture;
layout(binding = 0) uniform sampler2D diffuseMap;

in vec4 vColour;
in vec2 vTexCoord;
out vec4 fragColour;

void main()
{
    fragColour = useTexture ? vColour * texture(diffuseMap, vTexCoord) : vColour;
}
#endif
