#ifndef __OgreParticleGpuUpdater_H__
#define __OgreParticleGpuUpdater_H__

#include "OgrePrerequisites.h"
#include "OgreHeaderPrefix.h"

namespace Ogre {

    // For UBO/SSBO. vec4-aligned.
    struct EmitterGpuData
    {
        uint32  type;          // enum
        uint32  count;         // particles to emit this step
        uint32  pad0, pad1;
        float   position[4];
        float   direction[4];
        float   params[4][4];  // shape-specific
    };

    struct GpuUpdateParams
    {
        Real     dt;
        uint32   seed;
        uint32   poolSize;
        std::vector<EmitterGpuData> emitCounts;
    };

    class _OgreExport ParticleGpuUpdater : public FXAlloc
    {
    public:
        virtual ~ParticleGpuUpdater() {}

        /// (Re)allocate buffers; called when the quota changes
        virtual void setPoolSize(size_t poolSize) = 0;
        /// Run one simulation step (reset, update, emit, finalize)
        virtual void dispatch(const GpuUpdateParams& params) = 0;
        /// Bind the particle buffers and indirect args for rendering
        virtual void bindForRender() = 0;
    };

    /** Implemented by a render system to create its updater. */
    class _OgreExport ParticleGpuUpdaterFactory
    {
    public:
        virtual ~ParticleGpuUpdaterFactory() {}
        virtual ParticleGpuUpdater* create(ParticleSystem* sys) = 0;
        virtual void destroy(ParticleGpuUpdater* u) = 0;
    };
}

#include "OgreHeaderSuffix.h"
#endif