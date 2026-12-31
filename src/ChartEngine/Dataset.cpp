// SPDX-License-Identifier: GPL-2.0-or-later
#include "Dataset.h"

#include <algorithm>
#include <cmath>

namespace ChartEngine {

std::atomic<int> Column::created_ = 0;

Column::Column(std::vector<double> &&values) : values_(std::move(values))
{
    created_++;
    bool any = false;
    double last = 0;
    for (double v : values_) {
        if (!std::isfinite(v)) { ascending_ = false; continue; }
        if (!any) origin_ = lowest_ = highest_ = v;
        else if (v < last) ascending_ = false;
        any = true;
        last = v;
        whole_ = whole_ && v == std::trunc(v);
        lowest_ = std::min(lowest_, v);
        highest_ = std::max(highest_, v);
    }
}

Column::Handle Column::make(std::vector<double> &&values) { return Handle(new Column(std::move(values))); }

std::span<const uint32_t> Column::thinned(int bucket) const
{
    std::lock_guard<std::mutex> lock(mutex_);
    auto found = thinned_.find(bucket);
    if (found != thinned_.end()) return found->second; // a map does not move what it holds

    std::vector<uint32_t> &keep = thinned_[bucket];
    const size_t n = values_.size(), size = size_t(bucket);
    keep.reserve(n / size * 2 + 2);
    bool gap = false;
    for (size_t start = 0; start < n; start += size) {
        const size_t end = std::min(start + size, n);
        size_t i = start;
        while (i < end) {
            if (!std::isfinite(values_[i])) {
                if (!gap) keep.push_back(uint32_t(i));
                gap = true;
                i++;
                continue;
            }
            size_t low = i, high = i;
            for (; i < end && std::isfinite(values_[i]); i++) {
                if (values_[i] < values_[low]) low = i;
                if (values_[i] > values_[high]) high = i;
            }
            gap = false;
            keep.push_back(uint32_t(std::min(low, high)));
            if (low != high) keep.push_back(uint32_t(std::max(low, high)));
        }
    }
    return keep;
}

Dataset::Handle Dataset::make(std::vector<Column::Handle> columns, QStringList keys, QStringList origins)
{
    return Handle(new Dataset(std::move(columns), std::move(keys), std::move(origins)));
}

Dataset::Handle Dataset::with(Column::Handle extra) const
{
    std::vector<Column::Handle> columns = columns_;
    columns.push_back(std::move(extra));
    return make(std::move(columns), keys_, origins_);
}

int thinningBucket(double samplesPerPixel)
{
    // Four buckets or more to a pixel. With fewer, noisy lines change visibly when
    // the bucket does. A bucket of less than four would not leave anything out.
    int bucket = 1;
    while (bucket * 8 <= samplesPerPixel) bucket *= 2;
    return bucket < 4 ? 1 : bucket;
}

std::pair<int, int> visibleSamples(const Column &x, double from, double to)
{
    if (!x.ascending()) return { 0, x.count() };
    auto v = x.values();
    const int first = int(std::lower_bound(v.begin(), v.end(), from) - v.begin());
    const int last = int(std::upper_bound(v.begin(), v.end(), to) - v.begin());
    return { std::max(0, first - 1), std::min(x.count(), last + 1) };
}

std::pair<int, int> samplesWithin(const Column &x, double from, double to, int count)
{
    const auto [first, end] = visibleSamples(x, from, to);
    int a = -1, b = -1;
    for (int i = first; i < std::min(end, count); i++) if (x[i] >= from && x[i] <= to) { if (a < 0) a = i; b = i; }
    return { a, b };
}

Nearest nearestSample(const Column &x, double value, int count)
{
    const auto [first, end] = visibleSamples(x, value, value);
    int best = -1;
    bool before = false, after = false;
    for (int i = first; i < std::min(end, count); i++) {
        if (!std::isfinite(x[i])) continue;
        before |= x[i] <= value;
        after |= x[i] >= value;
        if (best < 0 || std::abs(x[i] - value) < std::abs(x[best] - value)) best = i;
    }
    return { best, before && after };
}

std::pair<Column::Handle, Column::Handle> stepped(const Column &x, const Column &y)
{
    std::vector<double> xs, ys;
    for (int i = 0; i < std::min(x.count(), y.count()); i++) {
        if (i) { xs.push_back(x[i]); ys.push_back(y[i-1]); }
        xs.push_back(x[i]);
        ys.push_back(y[i]);
    }
    return { Column::make(std::move(xs)), Column::make(std::move(ys)) };
}

}
