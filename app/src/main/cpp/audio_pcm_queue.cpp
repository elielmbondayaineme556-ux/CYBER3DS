#include "audio_pcm_queue.h"

#include <limits>

namespace cyber3ds {

PcmQueue::PcmQueue(std::size_t capacityFrames, std::size_t channels) noexcept {
    if (capacityFrames == 0U || (channels != 1U && channels != 2U) ||
        capacityFrames > std::numeric_limits<std::size_t>::max() / channels) {
        return;
    }
    try {
        samples_.resize(capacityFrames * channels);
        capacityFrames_ = capacityFrames;
        channels_ = channels;
    } catch (...) {
        samples_.clear();
    }
}

bool PcmQueue::valid() const noexcept {
    return capacityFrames_ != 0U && channels_ != 0U &&
           samples_.size() == capacityFrames_ * channels_;
}
std::size_t PcmQueue::capacityFrames() const noexcept { return capacityFrames_; }
std::size_t PcmQueue::queuedFrames() const noexcept { return queuedFrames_; }
std::size_t PcmQueue::availableFrames() const noexcept {
    return capacityFrames_ - queuedFrames_;
}
std::size_t PcmQueue::channels() const noexcept { return channels_; }

bool PcmQueue::push(const std::int16_t* samples, std::size_t frameCount) noexcept {
    if (!valid() || (frameCount != 0U && samples == nullptr) ||
        frameCount > availableFrames()) return false;
    for (std::size_t frame = 0U; frame < frameCount; ++frame) {
        const std::size_t dst = ((readFrame_ + queuedFrames_ + frame) %
                                 capacityFrames_) * channels_;
        for (std::size_t channel = 0U; channel < channels_; ++channel) {
            samples_[dst + channel] = samples[frame * channels_ + channel];
        }
    }
    queuedFrames_ += frameCount;
    return true;
}

bool PcmQueue::pop(std::int16_t* samples, std::size_t frameCount) noexcept {
    if (!valid() || (frameCount != 0U && samples == nullptr) ||
        frameCount > queuedFrames_) return false;
    for (std::size_t frame = 0U; frame < frameCount; ++frame) {
        const std::size_t src = ((readFrame_ + frame) % capacityFrames_) * channels_;
        for (std::size_t channel = 0U; channel < channels_; ++channel) {
            samples[frame * channels_ + channel] = samples_[src + channel];
        }
    }
    readFrame_ = (readFrame_ + frameCount) % capacityFrames_;
    queuedFrames_ -= frameCount;
    return true;
}

void PcmQueue::clear() noexcept {
    readFrame_ = 0U;
    queuedFrames_ = 0U;
}

}  // namespace cyber3ds
