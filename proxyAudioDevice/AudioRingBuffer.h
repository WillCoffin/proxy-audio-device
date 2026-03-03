#ifndef __AudioRingBuffer_h__
#define __AudioRingBuffer_h__

#include <CoreServices/CoreServices.h>
#include <atomic>

// Lock-free single-producer single-consumer ring buffer for audio data.
// Producer (Store) and consumer (Fetch) can operate concurrently without
// external locking. Clear() must only be called when no concurrent
// Store/Fetch is in progress.
class AudioRingBuffer {
  public:
    AudioRingBuffer(UInt32 bytesPerFrame, UInt32 capacityFrames);
    ~AudioRingBuffer();

    void Allocate(UInt32 bytesPerFrame, UInt32 capacityFrames);
    void Clear();
    bool Store(const Byte *data, UInt32 nFrames, SInt64 frameNumber);
    bool Fetch(Byte *data, UInt32 nFrames, SInt64 frameNumber);

    // Compute byte offset into circular buffer for a given frame number.
    // Uses local copies of start state to avoid extra atomic loads.
    UInt32 FrameOffset(SInt64 frameNumber, UInt32 startOffset, SInt64 startFrame) {
        return (startOffset + UInt32(frameNumber - startFrame) * mBytesPerFrame) % mCapacityBytes;
    }

    UInt32 mBytesPerFrame;
    UInt32 mCapacityFrames;
    UInt32 mCapacityBytes;
    Byte *mBuffer;
    std::atomic<UInt32> mStartOffset;
    std::atomic<SInt64> mStartFrame;
    std::atomic<SInt64> mEndFrame;
};

#endif // __AudioRingBuffer_h__
