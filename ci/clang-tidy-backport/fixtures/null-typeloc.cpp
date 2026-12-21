#include <type_traits>
namespace PR91872 {
enum expression_template_option {value1,value2};
template <typename T> struct number_category {static const int value=0;};
constexpr int number_kind_complex=1;
template <typename T,expression_template_option E> struct number {using type=T;};
template <typename T> struct component_type {using type=T;};
template <class T,expression_template_option E>
inline typename std::enable_if<number_category<T>::value==number_kind_complex,component_type<number<T,E>>>::type::type abs(const number<T,E>& v){return {};}
}
