#pragma once
#include <cstddef>
#include <utility>

namespace BoxShadowObservation::detail {
struct EventExtent { std::size_t size; };

// Validate before iterator arithmetic; the tagged extent cannot swap with offset.
template<class Difference>
bool checkedEventOffset(std::size_t offset, EventExtent extent, Difference& converted) noexcept {
    if(offset>extent.size||!std::in_range<Difference>(offset))return false;
    converted=static_cast<Difference>(offset);
    return true;
}
}
