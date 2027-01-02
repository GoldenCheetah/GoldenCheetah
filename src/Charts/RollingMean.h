// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_RollingMean_h
#define GC_RollingMean_h

#include <span>
#include <vector>

// A value for each whole second from 0 to last, which is the mean of the samples in that many seconds up to it. Of a sample
// each second that is as many samples. Times are in order, and samples count the same however long they last. With none to go
// on it is the last there was, if that was no longer ago than this, and then what is given for that, or the value before when
// that is a NaN
inline std::vector<double>
rollingMean(std::span<const double> times, std::span<const double> values, int seconds, int last, double nothing = 0)
{
    std::vector<double> means;
    means.reserve(size_t(last) + 1);
    double total = 0;
    size_t first = 0, next = 0; // those that count are from first up to next
    for (int at = 0; at <= last; at++) {
        for (; next < times.size() && times[next] <= at; next++) total += values[next];
        for (; first < next && times[first] <= at - seconds; first++) total -= values[first];
        if (first < next) means.push_back(total / double(next - first));
        else if (next && times[next - 1] >= at - seconds) means.push_back(values[next - 1]);
        else if (nothing == nothing) means.push_back(nothing);
        else means.push_back(means.empty() ? (values.empty() ? 0 : values[0]) : means.back());
    }
    return means;
}

// The same, but each is the last sample there was by then, for what has no mean, as a gear
inline std::vector<double>
lastBySecond(std::span<const double> times, std::span<const double> values, int last)
{
    std::vector<double> lasts;
    lasts.reserve(size_t(last) + 1);
    double now = 0;
    size_t next = 0;
    for (int at = 0; at <= last; at++) {
        for (; next < times.size() && times[next] <= at; next++) now = values[next];
        lasts.push_back(now);
    }
    return lasts;
}

#endif
