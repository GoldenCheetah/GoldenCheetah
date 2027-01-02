// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ChartEngine_Dataset_h
#define GC_ChartEngine_Dataset_h

#include <QStringList>
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <vector>

namespace ChartEngine {

// One column of samples. It is never changed or copied once made, so anything
// may hold on to it. A missing value is a NaN, never a zero.
class Column
{
public:
    using Handle = std::shared_ptr<const Column>;

    static Handle make(std::vector<double> &&values);

    Column(const Column &) = delete;
    Column &operator=(const Column &) = delete;

    std::span<const double> values() const { return values_; }
    int count() const { return int(values_.size()); }
    double operator[](int i) const { return values_[size_t(i)]; }

    double lowest() const { return lowest_; }   // of the values present
    double highest() const { return highest_; }
    double origin() const { return origin_; }   // what 32-bit values are relative to
    bool ascending() const { return ascending_; }
    bool whole() const { return whole_; }       // none has a fraction

    // The samples to draw when there are too many: the lowest and highest of each
    // bucket, in order, and one missing sample wherever there is a gap. Made once
    // for each size of bucket, which is a power of two.
    std::span<const uint32_t> thinned(int bucket) const;

    static int created() { return created_; }   // so that tests can see a copy being made

private:
    explicit Column(std::vector<double> &&values);

    const std::vector<double> values_;
    double lowest_ = 0, highest_ = 0, origin_ = 0;
    bool ascending_ = true, whole_ = true;

    mutable std::mutex mutex_;
    mutable std::map<int, std::vector<uint32_t>> thinned_;

    static std::atomic<int> created_;
};

// Columns that belong together, for one subject. Adding a derived column makes a
// new Dataset that shares the others.
class Dataset
{
public:
    using Handle = std::shared_ptr<const Dataset>;

    static Handle make(std::vector<Column::Handle> columns, QStringList keys = QStringList(), QStringList origins = QStringList());
    Handle with(Column::Handle extra) const;

    Dataset(const Dataset &) = delete;
    Dataset &operator=(const Dataset &) = delete;

    const Column::Handle &column(int i) const { return columns_[size_t(i)]; }
    int columns() const { return int(columns_.size()); }
    const QStringList &keys() const { return keys_; } // what each sample stands for, when it is a zone or a week
    const QStringList &origins() const { return origins_; } // the activity each sample came from, when there are many

private:
    Dataset(std::vector<Column::Handle> &&columns, QStringList &&keys, QStringList &&origins) :
        columns_(std::move(columns)), keys_(std::move(keys)), origins_(std::move(origins)) {}

    const std::vector<Column::Handle> columns_;
    const QStringList keys_, origins_;
};

// The bucket to use with this many samples to a pixel, or 1 to draw them all
int thinningBucket(double samplesPerPixel);

// the samples in from..to and one either side, as first and one past the last
std::pair<int, int> visibleSamples(const Column &x, double from, double to);

// The first and last of the first so many that are in a range, or -1 when none is
std::pair<int, int> samplesWithin(const Column &x, double from, double to, int count);

// The one of the first so many that is nearest to a value, or -1, and whether the value is between samples
struct Nearest { int sample = -1; bool between = false; };
Nearest nearestSample(const Column &x, double value, int count);

// A line through these goes along to the next sample, and then up or down to it
std::pair<Column::Handle, Column::Handle> stepped(const Column &x, const Column &y);

}
#endif
