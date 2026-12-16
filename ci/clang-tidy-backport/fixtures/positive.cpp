#include <type_traits>

template <typename T>
std::enable_if_t<std::is_integral_v<T>, int> positive(T value) {
    return value;
}
