/*
-----------------------------------------------------------------------------
This source file is part of OGRE
    (Object-oriented Graphics Rendering Engine)
For the latest info, see http://www.ogre3d.org/

Copyright (c) 2000-2014 Torus Knot Software Ltd

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
-----------------------------------------------------------------------------
*/
#include "OgrePointEmitter.h"
#include "OgreParticle.h"



namespace Ogre {

    //-----------------------------------------------------------------------
    PointEmitter::PointEmitter(ParticleSystem* psys)
        :ParticleEmitter(psys)
    {
        mType = "Point";
        // Set up parameters
        if (createParamDictionary("PointEmitter"))
        {
            addBaseParameters();
        }
        // No custom parameters
    }
    //-----------------------------------------------------------------------
    void PointEmitter::_initParticle(Particle* pParticle)
    {
        // Very simple emitter, uses default implementations with no modification

        // Call superclass
        ParticleEmitter::_initParticle(pParticle);

        // Point emitter emits from own position
        pParticle->mPosition = mPosition;

        // Generate complex data by reference
        genEmissionColour(pParticle->mColour);
        genEmissionDirection( pParticle->mPosition, pParticle->mDirection );
        genEmissionVelocity(pParticle->mDirection);

        // Generate simpler data
        pParticle->mTimeToLive = pParticle->mTotalTimeToLive = genEmissionTTL();
        
    }
    //-----------------------------------------------------------------------
    bool PointEmitter::getGpuData(EmitterGpuData& data) const
    {
        // the position is constant, so the direction is as well
        Vector3 dir = mUseDirPositionRef ? (mPosition - mDirPositionRef).normalisedCopy() : mDirection;
        Vector3 up = mUseDirPositionRef ? dir.perpendicular() : mUp;

        data.position = Vector4f(mPosition.x, mPosition.y, mPosition.z, 1);
        data.direction = Vector4f(dir.x, dir.y, dir.z, 1 - std::cos(mAngle.valueRadians()));
        data.up = Vector4f(up.x, up.y, up.z, 0);
        data.colourStart = Vector4f(mColourRangeStart.ptr());
        data.colourEnd = Vector4f(mColourRangeEnd.ptr());
        data.ttlSpeed = Vector4f(mMinTTL, mMaxTTL, mMinSpeed, mMaxSpeed);
        return true;
    }
}


