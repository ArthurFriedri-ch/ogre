// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.
#ifndef __GL3PlusParticleGpuUpdater_H__
#define __GL3PlusParticleGpuUpdater_H__

#include "OgreGL3PlusPrerequisites.h"
#include "OgreHardwareBuffer.h"
#include "OgreParticleGpuUpdater.h"
#include "OgreRenderOperation.h"

namespace Ogre {
    /** Simulates particles using compute shaders, see ParticleGpu.glsl

        New particles are written to consecutive slots of the pool, wrapping around at the end. Slots that are still
        in use are skipped. All slots are drawn, but the vertex shader discards the ones without a living particle.
    */
    class GL3PlusParticleGpuUpdater : public ParticleGpuUpdater
    {
    public:
        GL3PlusParticleGpuUpdater(GL3PlusRenderSystem* renderSystem, ParticleSystem* parent);

        void setPoolSize(size_t poolSize) override;
        void clear() override;
        void dispatch(const GpuUpdateParams& params) override;

        const MaterialPtr& getMaterial(void) const override;
        void getRenderOperation(RenderOperation& op) override;
        bool preRender(SceneManager* sm, RenderSystem* rsys) override;
        void getWorldTransforms(Matrix4* xform) const override;
        Real getSquaredViewDepth(const Camera* cam) const override;
        const LightList& getLights(void) const override;
    private:
        struct Programs;

        void bindParticles();

        GL3PlusRenderSystem* mRenderSystem;
        ParticleSystem* mParent;
        std::shared_ptr<Programs> mPrograms;
        HardwareBufferPtr mParticles;
        VertexData mVertexData; // empty, but drawing requires a VAO
        uint32 mPoolSize;
        uint32 mNextSlot;
        uint32 mSeed;
    };
}

#endif
