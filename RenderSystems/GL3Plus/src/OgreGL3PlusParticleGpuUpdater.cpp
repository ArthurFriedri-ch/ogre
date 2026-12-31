// This file is part of the OGRE project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at https://www.ogre3d.org/licensing.

#include "OgreGL3PlusParticleGpuUpdater.h"
#include "OgreAutoParamDataSource.h"
#include "OgreBillboardParticleRenderer.h"
#include "OgreCamera.h"
#include "OgreGL3PlusHardwareBuffer.h"
#include "OgreGL3PlusHardwareBufferManager.h"
#include "OgreGL3PlusRenderSystem.h"
#include "OgreGL3PlusStateCacheManager.h"
#include "OgreGLVertexArrayObject.h"
#include "OgreParticleSystem.h"
#include "OgrePass.h"
#include "OgreSceneManager.h"
#include "OgreSceneNode.h"
#include "OgreTechnique.h"

namespace Ogre {
    // these must match ParticleGpu.glsl
    static const size_t PARTICLE_VEC4S = 3;
    static const GLuint WORKGROUP_SIZE = 64;

    static GLuint createProgram(const String& source, std::initializer_list<std::pair<GLenum, const char*>> stages)
    {
        GLuint program = glCreateProgram();
        String log;
        for (const auto& stage : stages)
        {
            String stageSource = String("#version 430\n#define ") + stage.second + "\n#line 1\n" + source;
            const char* src = stageSource.c_str();
            GLuint shader = glCreateShader(stage.first);
            glShaderSource(shader, 1, &src, NULL);
            glCompileShader(shader);

            char buf[2048] = "";
            glGetShaderInfoLog(shader, sizeof(buf), NULL, buf);
            log += buf;

            glAttachShader(program, shader);
            glDeleteShader(shader); // deferred until the program is deleted
        }
        OGRE_CHECK_GL_ERROR(glLinkProgram(program));

        GLint linked = 0;
        glGetProgramiv(program, GL_LINK_STATUS, &linked);
        if (!linked)
        {
            glDeleteProgram(program);
            OGRE_EXCEPT(Exception::ERR_RENDERINGAPI_ERROR, "Failed to build ParticleGpu.glsl: " + log);
        }
        return program;
    }

    struct GL3PlusParticleGpuUpdater::Programs
    {
        GLuint update = 0, emit = 0, render = 0;

        Programs()
        {
            String src = ResourceGroupManager::getSingleton().openResource("ParticleGpu.glsl", RGN_INTERNAL)->getAsString();
            update = createProgram(src, {{GL_COMPUTE_SHADER, "PARTICLE_UPDATE"}});
            emit = createProgram(src, {{GL_COMPUTE_SHADER, "PARTICLE_EMIT"}});
            render = createProgram(src, {{GL_VERTEX_SHADER, "PARTICLE_VERTEX"}, {GL_FRAGMENT_SHADER, "PARTICLE_FRAGMENT"}});
        }
        ~Programs()
        {
            glDeleteProgram(update);
            glDeleteProgram(emit);
            glDeleteProgram(render);
        }

        /// shared by all updaters
        static std::shared_ptr<Programs> get()
        {
            static std::weak_ptr<Programs> instance;
            auto ret = instance.lock();
            if (!ret)
                instance = ret = std::make_shared<Programs>();
            return ret;
        }
    };

    /// Restores the active program, so OGRE does not notice that we changed it
    struct ProgramGuard
    {
        GLint previous;
        ProgramGuard() { glGetIntegerv(GL_CURRENT_PROGRAM, &previous); }
        ~ProgramGuard() { glUseProgram(previous); }
    };

    static void dispatchCompute(uint32 count)
    {
        OGRE_CHECK_GL_ERROR(glDispatchCompute((count + WORKGROUP_SIZE - 1) / WORKGROUP_SIZE, 1, 1));
        OGRE_CHECK_GL_ERROR(glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT));
    }

    GL3PlusParticleGpuUpdater::GL3PlusParticleGpuUpdater(GL3PlusRenderSystem* renderSystem, ParticleSystem* parent)
        : mRenderSystem(renderSystem), mParent(parent), mPrograms(Programs::get()), mPoolSize(0), mNextSlot(0),
          mSeed(uint32(Math::UnitRandom() * 0xFFFFFF)) // systems should not all emit the same pattern
    {
    }

    void GL3PlusParticleGpuUpdater::setPoolSize(size_t poolSize)
    {
        if (poolSize == mPoolSize)
            return;

        mPoolSize = uint32(poolSize);
        mParticles = static_cast<GL3PlusHardwareBufferManager&>(HardwareBufferManager::getSingleton())
                         .createShaderStorageBuffer(poolSize * PARTICLE_VEC4S * sizeof(Vector4f), HBU_GPU_ONLY);
        clear();
    }

    void GL3PlusParticleGpuUpdater::clear()
    {
        if (!mParticles)
            return;

        // negative time to live marks a slot as free
        std::vector<float> data(mParticles->getSizeInBytes() / sizeof(float), -1.0f);
        mParticles->writeData(0, mParticles->getSizeInBytes(), data.data(), true);
        mNextSlot = 0;
    }

    void GL3PlusParticleGpuUpdater::bindParticles()
    {
        static_cast<GL3PlusHardwareBuffer*>(mParticles.get())->setGLBufferBinding(0);
        // This also changed the generic binding point behind the back of the state cache.
        // So make sure that the next storage buffer to be written is really bound.
        mRenderSystem->_getStateCacheManager()->bindGLBuffer(GL_SHADER_STORAGE_BUFFER, 0);
    }

    void GL3PlusParticleGpuUpdater::dispatch(const GpuUpdateParams& params)
    {
        ProgramGuard guard;
        bindParticles();

        // locations as in ParticleGpu.glsl
        OGRE_CHECK_GL_ERROR(glUseProgram(mPrograms->update));
        OGRE_CHECK_GL_ERROR(glUniform1f(0, params.dt));
        OGRE_CHECK_GL_ERROR(glUniform1ui(1, GLuint(params.affectors.size())));
        if (!params.affectors.empty())
            OGRE_CHECK_GL_ERROR(glUniform4fv(2, GLsizei(params.affectors.size() * 2), params.affectors[0].force.ptr()));
        dispatchCompute(mPoolSize);

        OGRE_CHECK_GL_ERROR(glUseProgram(mPrograms->emit));
        OGRE_CHECK_GL_ERROR(glUniform1f(0, params.dt));
        for (const auto& e : params.emitters)
        {
            uint32 count = std::min(e.count, mPoolSize);
            OGRE_CHECK_GL_ERROR(glUniform1ui(1, count));
            OGRE_CHECK_GL_ERROR(glUniform1ui(2, mNextSlot));
            OGRE_CHECK_GL_ERROR(glUniform1ui(3, mSeed++));
            OGRE_CHECK_GL_ERROR(glUniform4fv(4, 6, e.position.ptr()));
            dispatchCompute(count);
            mNextSlot = (mNextSlot + count) % mPoolSize;
        }
    }

    static BillboardSet* getBillboardSet(ParticleSystem* sys)
    {
        // type is ensured by ParticleSystem::canSimulateOnGpu
        return static_cast<BillboardParticleRenderer*>(sys->getRenderer())->getBillboardSet();
    }

    const MaterialPtr& GL3PlusParticleGpuUpdater::getMaterial(void) const
    {
        return getBillboardSet(mParent)->getMaterial();
    }

    void GL3PlusParticleGpuUpdater::getRenderOperation(RenderOperation& op)
    {
        // only for consistency, the actual draw call is issued in preRender
        op.vertexData = &mVertexData;
        op.operationType = RenderOperation::OT_TRIANGLE_STRIP;
        op.useIndexes = false;
    }

    void GL3PlusParticleGpuUpdater::getWorldTransforms(Matrix4* xform) const
    {
        *xform = mParent->getKeepParticlesInLocalSpace() ? Matrix4(mParent->_getParentNodeFullTransform())
                                                         : Matrix4::IDENTITY;
    }

    Real GL3PlusParticleGpuUpdater::getSquaredViewDepth(const Camera* cam) const
    {
        return mParent->getParentNode()->getSquaredViewDepth(cam);
    }

    const LightList& GL3PlusParticleGpuUpdater::getLights(void) const { return mParent->queryLights(); }

    bool GL3PlusParticleGpuUpdater::preRender(SceneManager* sm, RenderSystem* rsys)
    {
        // The render state of the pass is already set, so we only have to replace the programs
        auto source = sm->_getAutoParamDataSource();

        Quaternion camQ = source->getCurrentCamera()->getDerivedOrientation();
        if (mParent->getKeepParticlesInLocalSpace())
            camQ = mParent->getParentNode()->convertWorldToLocalOrientation(camQ);
        Vector3 right = camQ * Vector3::UNIT_X * mParent->getDefaultWidth();
        Vector3 up = camQ * Vector3::UNIT_Y * mParent->getDefaultHeight();

        const Matrix4& wvp = source->getWorldViewProjMatrix();
        float worldViewProj[16];
        for (int i = 0; i < 16; i++)
            worldViewProj[i] = wvp[i / 4][i % 4];

        // the current pass might be generated by the RTSS, so look at the one written by the user
        auto technique = getMaterial()->getTechnique(0);
        auto pass = technique->getPass(
            std::min<unsigned short>(source->getCurrentPass()->getIndex(), technique->getNumPasses() - 1));

        ProgramGuard guard;
        // locations as in ParticleGpu.glsl
        OGRE_CHECK_GL_ERROR(glUseProgram(mPrograms->render));
        OGRE_CHECK_GL_ERROR(glUniformMatrix4fv(0, 1, GL_TRUE, worldViewProj));
        OGRE_CHECK_GL_ERROR(glUniform3f(1, right.x, right.y, right.z));
        OGRE_CHECK_GL_ERROR(glUniform3f(2, up.x, up.y, up.z));
        OGRE_CHECK_GL_ERROR(glUniform1i(3, pass->getVertexColourTracking() != TVC_NONE));
        OGRE_CHECK_GL_ERROR(glUniform1i(4, pass->getNumTextureUnitStates() > 0));
        OGRE_CHECK_GL_ERROR(glUniform1i(5, getBillboardSet(mParent)->getBillboardType() == BBT_ORIENTED_SELF));

        static_cast<GLVertexArrayObject*>(mVertexData.vertexDeclaration)->bind(mRenderSystem);
        bindParticles();
        OGRE_CHECK_GL_ERROR(glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, mPoolSize));

        return false; // skip the regular draw call
    }
}
