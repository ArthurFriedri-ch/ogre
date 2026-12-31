// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
#ifndef __OgreParticleGpuUpdater_H__
#define __OgreParticleGpuUpdater_H__

#include "OgrePrerequisites.h"
#include "OgreRenderable.h"
#include "OgreHeaderPrefix.h"

namespace Ogre {
    /// Emitter state for one step. The vectors are uploaded verbatim, so keep in sync with ParticleGpu.glsl
    struct EmitterGpuData
    {
        Vector4f position;
        Vector4f direction;   ///< w = 1 - cos(max. deviation angle)
        Vector4f up;
        Vector4f colourStart;
        Vector4f colourEnd;
        Vector4f ttlSpeed;    ///< min TTL, max TTL, min speed, max speed
        uint32 count;         ///< particles to emit in this step
    };

    /// Affector state for one step, see EmitterGpuData
    struct AffectorGpuData
    {
        Vector4f force = Vector4f(0, 0, 0, 1); ///< w = 1: add, w = 0: average
        Vector4f colourChange = Vector4f(0.0f); ///< per second
    };

    struct GpuUpdateParams
    {
        float dt;
        std::vector<EmitterGpuData> emitters;
        std::vector<AffectorGpuData> affectors;
    };

    /// Simulates the particles of one ParticleSystem on the GPU and draws them as a Renderable
    class _OgreExport ParticleGpuUpdater : public Renderable, public FXAlloc
    {
    public:
        /// must match ParticleGpu.glsl
        static const size_t MAX_AFFECTORS = 8;

        /// Set the maximum number of particles. Discards the existing ones, if it changes.
        virtual void setPoolSize(size_t poolSize) = 0;
        /// Discard all particles
        virtual void clear() = 0;
        /// Run one simulation step
        virtual void dispatch(const GpuUpdateParams& params) = 0;
    };
}

#include "OgreHeaderSuffix.h"
#endif
