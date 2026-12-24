// A rolling 24 h record of two values for a graph: one point per bucket (the mean of every sample in it), oldest
// first. Held in RAM only, so it starts empty after a restart.
#pragma once
#include <cmath>
#include <cstdint>

namespace reef {

class History {
public:
    static constexpr int kPoints = 108;                         // one per pixel column of the graph
    static constexpr uint32_t kBucketMs = 24u * 3600000u / kPoints;   // 13 min 20 s

    // call every tick; NAN is skipped (a probe offline), so a bucket with no good sample stays a gap
    void sample(uint32_t now, float a, float b) {
        if (!started_) {
            started_ = true;
            bucketStart_ = now;
        }
        while (now - bucketStart_ >= kBucketMs) {   // close the bucket (and any empty ones after it)
            push();
            bucketStart_ += kBucketMs;
        }
        if (!std::isnan(a)) sumA_ += a, ++nA_;
        if (!std::isnan(b)) sumB_ += b, ++nB_;
    }
    int count() const { return n_ + 1; }   // closed points plus the one filling now
    // point i, 0 = oldest; the last one is the bucket still filling (so the graph reaches "now")
    float a(int i) const { return i == n_ ? (nA_ ? static_cast<float>(sumA_ / nA_) : NAN) : a_[index(i)]; }
    float b(int i) const { return i == n_ ? (nB_ ? static_cast<float>(sumB_ / nB_) : NAN) : b_[index(i)]; }

private:
    void push() {
        a_[head_] = nA_ ? static_cast<float>(sumA_ / nA_) : NAN;
        b_[head_] = nB_ ? static_cast<float>(sumB_ / nB_) : NAN;
        head_ = (head_ + 1) % (kPoints - 1);
        if (n_ < kPoints - 1) ++n_;
        sumA_ = sumB_ = 0;
        nA_ = nB_ = 0;
    }
    int index(int i) const { return (head_ - n_ + i + 2 * (kPoints - 1)) % (kPoints - 1); }

    float a_[kPoints - 1] = {}, b_[kPoints - 1] = {};   // closed buckets, a ring
    int head_ = 0, n_ = 0;
    double sumA_ = 0, sumB_ = 0;
    uint32_t nA_ = 0, nB_ = 0;
    uint32_t bucketStart_ = 0;
    bool started_ = false;
};

}  // namespace reef
