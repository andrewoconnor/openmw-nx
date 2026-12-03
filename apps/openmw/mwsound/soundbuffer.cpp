#include "soundbuffer.hpp"

#include "../mwbase/environment.hpp"
#include "../mwworld/esmstore.hpp"

#include <components/debug/debuglog.hpp>
#include <components/esm3/loadsoun.hpp>
#include <components/esm4/loadsndr.hpp>
#include <components/esm4/loadsoun.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/settings/values.hpp>
#include <components/vfs/pathutil.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <exception>
#include <unordered_set>

namespace MWSound
{
    namespace
    {
        constexpr VFS::Path::NormalizedView soundDir("sound");
        constexpr VFS::Path::ExtensionView mp3("mp3");

        struct AudioParams
        {
            float mAudioDefaultMinDistance;
            float mAudioDefaultMaxDistance;
            float mAudioMinDistanceMult;
            float mAudioMaxDistanceMult;
        };

        AudioParams makeAudioParams(const MWWorld::Store<ESM::GameSetting>& settings)
        {
            AudioParams params;
            params.mAudioDefaultMinDistance = settings.find("fAudioDefaultMinDistance")->mValue.getFloat();
            params.mAudioDefaultMaxDistance = settings.find("fAudioDefaultMaxDistance")->mValue.getFloat();
            params.mAudioMinDistanceMult = settings.find("fAudioMinDistanceMult")->mValue.getFloat();
            params.mAudioMaxDistanceMult = settings.find("fAudioMaxDistanceMult")->mValue.getFloat();
            return params;
        }
    }

    SoundBufferPool::SoundBufferPool(SoundOutput& output)
        : mOutput(&output)
        , mBufferCacheMax(Settings::sound().mBufferCacheMax * 1024 * 1024)
        , mBufferCacheMin(
              std::min(static_cast<std::size_t>(Settings::sound().mBufferCacheMin) * 1024 * 1024, mBufferCacheMax))
    {
    }

    SoundBufferPool::~SoundBufferPool()
    {
        clear();
    }

    SoundBuffer* SoundBufferPool::lookup(const ESM::RefId& soundId) const
    {
        const auto it = mBufferNameMap.find(soundId);
        if (it != mBufferNameMap.end())
        {
            SoundBuffer* sfx = it->second;
            if (sfx->getHandle() != nullptr)
                return sfx;
        }
        return nullptr;
    }

    SoundBuffer* SoundBufferPool::lookup(VFS::Path::NormalizedView fileName) const
    {
        const auto it = mBufferFileNameMap.find(fileName);
        if (it != mBufferFileNameMap.end())
        {
            SoundBuffer* sfx = it->second;
            if (sfx->getHandle() != nullptr)
                return sfx;
        }
        return nullptr;
    }

    SoundBuffer* SoundBufferPool::loadSfx(SoundBuffer* sfx)
    {
        if (sfx->getHandle() != nullptr)
            return sfx;

        const auto start = std::chrono::steady_clock::now();
        const std::size_t failedBefore = mOutput->getFailedLoads();
        auto [handle, size] = mOutput->loadSound(sfx->getResourceName());
        ++mStats.mMisses;
        mStats.mMissSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        if (handle == nullptr || mOutput->getFailedLoads() != failedBefore)
            ++mStats.mFailedLoads;
        if (handle == nullptr)
            return {};

        sfx->mHandle = handle;

        mBufferCacheSize += size;
        if (mBufferCacheSize > mBufferCacheMax)
        {
            unloadUnused();
            if (!mUnusedBuffers.empty() && mBufferCacheSize > mBufferCacheMax)
                Log(Debug::Warning) << "No unused sound buffers to free, using " << mBufferCacheSize << " bytes!";
        }
        mUnusedBuffers.push_front(sfx);

        return sfx;
    }

    void SoundBufferPool::insertStoreSounds()
    {
        if (!mBufferNameMap.empty())
            return;
        const MWWorld::ESMStore* esmstore = MWBase::Environment::get().getESMStore();
        for (const ESM::Sound& sound : esmstore->get<ESM::Sound>())
            insertSound(sound.mId, sound);
        for (const ESM4::Sound& sound : esmstore->get<ESM4::Sound>())
            insertSound(sound.mId, sound);
        for (const ESM4::SoundReference& sound : esmstore->get<ESM4::SoundReference>())
            insertSound(sound.mId, sound);
    }

    SoundBufferPool::PreloadResult SoundBufferPool::preload(std::size_t budget)
    {
        PreloadResult result;
        insertStoreSounds();

        std::unordered_set<VFS::Path::Normalized, VFS::Path::Hash, std::equal_to<>> decoded;
        for (const SoundBuffer& sfx : mSoundBuffers)
            if (sfx.getHandle() != nullptr)
                decoded.insert(sfx.getResourceName());

        constexpr std::size_t slowestCount = 5;
        bool overBudget = false;
        for (const ESM::Sound& sound : MWBase::Environment::get().getESMStore()->get<ESM::Sound>())
        {
            ++result.mRecords;
            const auto found = mBufferNameMap.find(sound.mId);
            if (found == mBufferNameMap.end())
                continue;
            SoundBuffer* const sfx = found->second;
            if (sfx->getHandle() != nullptr)
            {
                ++result.mAlreadyLoaded;
                continue;
            }
            if (overBudget)
            {
                ++result.mOverBudget;
                continue;
            }

            const auto start = std::chrono::steady_clock::now();
            const std::size_t failedBefore = mOutput->getFailedLoads();
            std::pair<Sound_Handle, std::size_t> loaded{ nullptr, 0 };
            try
            {
                loaded = mOutput->loadSound(sfx->getResourceName());
            }
            catch (const std::exception& e)
            {
                Log(Debug::Error) << "Failed to preload sound " << sfx->getResourceName() << ": " << e.what();
            }
            const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

            if (loaded.first == nullptr || mOutput->getFailedLoads() != failedBefore)
                ++result.mFailed;
            if (loaded.first == nullptr)
                continue;

            if (mBufferCacheSize + loaded.second > budget)
            {
                mOutput->unloadSound(loaded.first);
                overBudget = true;
                ++result.mOverBudget;
                continue;
            }

            sfx->mHandle = loaded.first;
            sfx->mPreloaded = true;
            mBufferCacheSize += loaded.second;
            mUnusedBuffers.push_front(sfx);
            ++result.mLoaded;
            result.mBytes += loaded.second;
            if (!decoded.insert(sfx->getResourceName()).second)
            {
                ++result.mDuplicates;
                result.mDuplicateBytes += loaded.second;
            }

            result.mSlowest.emplace_back(sfx->getResourceName(), seconds);
            std::sort(result.mSlowest.begin(), result.mSlowest.end(),
                [](const auto& l, const auto& r) { return l.second > r.second; });
            if (result.mSlowest.size() > slowestCount)
                result.mSlowest.pop_back();
        }
        return result;
    }

    SoundBuffer* SoundBufferPool::load(const ESM::RefId& soundId)
    {
        insertStoreSounds();

        SoundBuffer* sfx;
        const auto it = mBufferNameMap.find(soundId);
        if (it != mBufferNameMap.end())
            sfx = it->second;
        else
        {
            const ESM::Sound* sound = MWBase::Environment::get().getESMStore()->get<ESM::Sound>().search(soundId);
            if (sound == nullptr)
                return {};
            sfx = insertSound(soundId, *sound);
        }

        return loadSfx(sfx);
    }

    SoundBuffer* SoundBufferPool::load(VFS::Path::NormalizedView fileName)
    {
        SoundBuffer* sfx;
        const auto it = mBufferFileNameMap.find(fileName);
        if (it != mBufferFileNameMap.end())
            sfx = it->second;
        else
            sfx = insertSound(fileName);

        return loadSfx(sfx);
    }

    void SoundBufferPool::clear()
    {
        for (auto& sfx : mSoundBuffers)
        {
            if (sfx.mHandle)
                mOutput->unloadSound(sfx.mHandle);
            sfx.mHandle = nullptr;
            sfx.mPreloaded = false;
        }

        mBufferFileNameMap.clear();
        mBufferNameMap.clear();
        mUnusedBuffers.clear();
    }

    SoundBuffer* SoundBufferPool::insertSound(VFS::Path::NormalizedView fileName)
    {
        static const AudioParams audioParams
            = makeAudioParams(MWBase::Environment::get().getESMStore()->get<ESM::GameSetting>());

        float volume = 1.f;
        float min = std::max(audioParams.mAudioDefaultMinDistance * audioParams.mAudioMinDistanceMult, 1.f);
        float max = std::max(min, audioParams.mAudioDefaultMaxDistance * audioParams.mAudioMaxDistanceMult);

        min = std::max(min, 1.0f);
        max = std::max(min, max);

        SoundBuffer& sfx = mSoundBuffers.emplace_back(fileName, volume, min, max);

        mBufferFileNameMap.emplace(fileName, &sfx);
        return &sfx;
    }

    SoundBuffer* SoundBufferPool::insertSound(const ESM::RefId& soundId, const ESM::Sound& sound)
    {
        static const AudioParams audioParams
            = makeAudioParams(MWBase::Environment::get().getESMStore()->get<ESM::GameSetting>());

        float volume = static_cast<float>(std::pow(10.0, (sound.mData.mVolume / 255.0 * 3348.0 - 3348.0) / 2000.0));
        float min = sound.mData.mMinRange;
        float max = sound.mData.mMaxRange;
        if (min == 0 && max == 0)
        {
            min = audioParams.mAudioDefaultMinDistance;
            max = audioParams.mAudioDefaultMaxDistance;
        }

        min *= audioParams.mAudioMinDistanceMult;
        max *= audioParams.mAudioMaxDistanceMult;
        min = std::max(min, 1.0f);
        max = std::max(min, max);

        SoundBuffer& sfx = mSoundBuffers.emplace_back(
            Misc::ResourceHelpers::correctSoundPath(VFS::Path::toNormalized(sound.mSound)), volume, min, max);

        mBufferNameMap.emplace(soundId, &sfx);
        return &sfx;
    }

    SoundBuffer* SoundBufferPool::insertSound(const ESM::RefId& soundId, const ESM4::Sound& sound)
    {
        VFS::Path::Normalized path = Misc::ResourceHelpers::correctResourcePath({ { soundDir } },
            VFS::Path::toNormalized(sound.mSoundFile), *MWBase::Environment::get().getResourceSystem()->getVFS(), mp3);
        float volume = 1, min = 1, max = 255; // TODO: needs research
        SoundBuffer& sfx = mSoundBuffers.emplace_back(std::move(path), volume, min, max);
        mBufferNameMap.emplace(soundId, &sfx);
        return &sfx;
    }

    SoundBuffer* SoundBufferPool::insertSound(const ESM::RefId& soundId, const ESM4::SoundReference& sound)
    {
        VFS::Path::Normalized path = Misc::ResourceHelpers::correctResourcePath({ { soundDir } },
            VFS::Path::toNormalized(sound.mSoundFile), *MWBase::Environment::get().getResourceSystem()->getVFS(), mp3);
        float volume = 1, min = 1, max = 255; // TODO: needs research
        // TODO: sound.mSoundId can link to another SoundReference, probably we will need to add additional lookups to
        // ESMStore.
        SoundBuffer& sfx = mSoundBuffers.emplace_back(std::move(path), volume, min, max);
        mBufferNameMap.emplace(soundId, &sfx);
        return &sfx;
    }

    void SoundBufferPool::unloadUnused()
    {
        while (!mUnusedBuffers.empty() && mBufferCacheSize > mBufferCacheMin)
        {
            SoundBuffer* const unused = mUnusedBuffers.back();

            const std::size_t size = mOutput->unloadSound(unused->getHandle());
            mBufferCacheSize -= size;
            ++mStats.mEvictions;
            mStats.mEvictedBytes += size;
            if (unused->mPreloaded)
                ++mStats.mEvictedPreloaded;
            unused->mHandle = nullptr;
            unused->mPreloaded = false;

            mUnusedBuffers.pop_back();
        }
    }
}
