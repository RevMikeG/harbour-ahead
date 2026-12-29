#pragma once

#include <algorithm>
#include <utility>

// Cumulative distances are finite, nondecreasing and indexed by route point.
// These searches work with both QVector and standard random-access containers.
namespace RouteProgress {

// Inclusive segment indices for a progress window. Retain both touching
// segments and all duplicate-distance points, just as the original scans did.
template<class Distances>
std::pair<int, int> segmentWindow(const Distances &distances, double lo, double hi)
{
    const int last = int(distances.size()) - 2;
    if (last < 0) return {0, -1};
    const auto first = distances.begin();
    const auto end = distances.end();
    const int low = std::min(last, int(std::lower_bound(first + 1, end, lo) - first) - 1);
    const int high = std::max(0, int(std::upper_bound(first, end - 1, hi) - first) - 1);
    return {low, std::max(low, high)};
}

// Last point at or before progress, retaining the first point when progress
// precedes the route. Returning the final point means nothing remains.
template<class Distances>
int pointAtProgress(const Distances &distances, double progress)
{
    if (distances.empty()) return -1;
    const auto first = distances.begin();
    return int(std::upper_bound(first + 1, distances.end(), progress) - first) - 1;
}

}
