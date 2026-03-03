#include "AudioRingBuffer.h"

AudioRingBuffer::AudioRingBuffer(UInt32 bytesPerFrame, UInt32 capacityFrames) : mBuffer(NULL) {
    Allocate(bytesPerFrame, capacityFrames);
}

AudioRingBuffer::~AudioRingBuffer() {
    if (mBuffer)
        free(mBuffer);
}

void AudioRingBuffer::Allocate(UInt32 bytesPerFrame, UInt32 capacityFrames) {
    if (mBuffer)
        free(mBuffer);

    mBytesPerFrame = bytesPerFrame;
    mCapacityFrames = capacityFrames;
    mCapacityBytes = bytesPerFrame * capacityFrames;
    mBuffer = (Byte *)malloc(mCapacityBytes);
    Clear();
}

void AudioRingBuffer::Clear() {
    memset(mBuffer, 0, mCapacityBytes);
    mStartOffset.store(0, std::memory_order_relaxed);
    mStartFrame.store(0, std::memory_order_relaxed);
    // Release on mEndFrame so that a concurrent Fetch sees consistent zeroed state
    mEndFrame.store(0, std::memory_order_release);
}

// Store is called by the producer (HAL IO thread via DoIOOperation).
// Uses release ordering on frame boundary updates so the consumer (Fetch)
// sees the data written to mBuffer before seeing the updated frame range.
bool AudioRingBuffer::Store(const Byte *data, UInt32 nFrames, SInt64 startFrame) {
    if (nFrames > mCapacityFrames)
        return false;

    // Load current state locally. Only the producer modifies these, so
    // relaxed loads are safe here.
    SInt64 localStartFrame = mStartFrame.load(std::memory_order_relaxed);
    SInt64 localEndFrame = mEndFrame.load(std::memory_order_relaxed);
    UInt32 localStartOffset = mStartOffset.load(std::memory_order_relaxed);

    SInt64 endFrame = startFrame + nFrames;
    if (startFrame >= localEndFrame + (SInt64)mCapacityFrames) {
        // writing more than one buffer ahead -- everything we have is now too far in the past
        memset(mBuffer, 0, mCapacityBytes);
        localStartOffset = 0;
        localStartFrame = 0;
        localEndFrame = 0;
        mStartOffset.store(0, std::memory_order_relaxed);
        mStartFrame.store(0, std::memory_order_relaxed);
        mEndFrame.store(0, std::memory_order_release);
    }

    if (localStartFrame == 0 && localEndFrame == 0) {
        // empty buffer
        localStartOffset = 0;
        localStartFrame = startFrame;
        localEndFrame = endFrame;
        memcpy(mBuffer, data, nFrames * mBytesPerFrame);

        // Publish: write data first, then update frame boundaries with release
        mStartOffset.store(localStartOffset, std::memory_order_relaxed);
        mStartFrame.store(localStartFrame, std::memory_order_relaxed);
        mEndFrame.store(localEndFrame, std::memory_order_release);
    } else {
        UInt32 offset0, offset1, nBytes;
        if (endFrame > localEndFrame) {
            // advancing (as will be usual with sequential stores)

            if (startFrame > localEndFrame) {
                // we are skipping some samples, so zero the range we are skipping
                offset0 = FrameOffset(localEndFrame, localStartOffset, localStartFrame);
                offset1 = FrameOffset(startFrame, localStartOffset, localStartFrame);
                if (offset0 < offset1)
                    memset(mBuffer + offset0, 0, offset1 - offset0);
                else {
                    nBytes = mCapacityBytes - offset0;
                    memset(mBuffer + offset0, 0, nBytes);
                    memset(mBuffer, 0, offset1);
                }
            }
            localEndFrame = endFrame;

            // except for the case of not having wrapped yet, we will normally
            // have to advance the start
            SInt64 newStart = localEndFrame - mCapacityFrames;
            if (newStart > localStartFrame) {
                localStartOffset = (UInt32)(localStartOffset + ((UInt64)newStart - localStartFrame) * mBytesPerFrame) % mCapacityBytes;
                localStartFrame = newStart;
            }
        }
        // now everything is lined up and we can just write the new data
        offset0 = FrameOffset(startFrame, localStartOffset, localStartFrame);
        offset1 = FrameOffset(endFrame, localStartOffset, localStartFrame);
        if (offset0 < offset1)
            memcpy(mBuffer + offset0, data, offset1 - offset0);
        else {
            nBytes = mCapacityBytes - offset0;
            memcpy(mBuffer + offset0, data, nBytes);
            memcpy(mBuffer, data + nBytes, offset1);
        }

        // Publish updated boundaries. Data is written above, so use release
        // ordering on the last store to ensure the consumer sees it all.
        mStartOffset.store(localStartOffset, std::memory_order_relaxed);
        mStartFrame.store(localStartFrame, std::memory_order_relaxed);
        mEndFrame.store(localEndFrame, std::memory_order_release);
    }

    return true;
}

// Fetch is called by the consumer (hardware output device IO proc).
// Uses acquire ordering on frame boundary loads so that data written
// by Store is visible before we read from mBuffer.
bool AudioRingBuffer::Fetch(Byte *data, UInt32 nFrames, SInt64 startFrame) {
    // Acquire load on mEndFrame pairs with release store in Store,
    // ensuring we see all data written before the frame boundary update.
    SInt64 localEndFrame = mEndFrame.load(std::memory_order_acquire);
    SInt64 localStartFrame = mStartFrame.load(std::memory_order_relaxed);
    UInt32 localStartOffset = mStartOffset.load(std::memory_order_relaxed);

    SInt64 endFrame = startFrame + nFrames;

    if (endFrame < localStartFrame || startFrame >= localEndFrame) {
        memset(data, 0, mBytesPerFrame * nFrames);
        return true;
    }

    bool bufferOverrun = false;

    if (startFrame < localStartFrame) {
        UInt64 bytes = (localStartFrame - startFrame) * mBytesPerFrame;
        memset(data, 0, bytes);
        startFrame = localStartFrame;
        data += bytes;
        bufferOverrun = true;
    }

    if (endFrame > localEndFrame) {
        UInt64 bytes = (endFrame - localEndFrame) * mBytesPerFrame;
        UInt64 offset = (localEndFrame - startFrame) * mBytesPerFrame;
        memset(data + offset, 0, bytes);
        endFrame = localEndFrame;
        bufferOverrun = true;
    }

    if (startFrame == endFrame) {
        return true;
    }

    UInt32 offset0 = FrameOffset(startFrame, localStartOffset, localStartFrame);
    UInt32 offset1 = FrameOffset(endFrame, localStartOffset, localStartFrame);

    if (offset0 < offset1)
        memcpy(data, mBuffer + offset0, offset1 - offset0);
    else {
        UInt32 nBytes = mCapacityBytes - offset0;
        memcpy(data, mBuffer + offset0, nBytes);
        memcpy(data + nBytes, mBuffer, offset1);
    }

    return bufferOverrun;
}
