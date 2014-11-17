#ifndef TYPE_MAP_H
#define TYPE_MAP_H

#include <boost/mpl/map/map10.hpp>

namespace conv3 {

struct empty_map {
};

template<typename> struct getter;

template <typename key, typename value, typename tail>
struct type_map : tail {
    typedef key key_type;
    typedef value value_type;
    typedef tail tail_type;

    type_map(const value& element_value, const tail& tail_value)
        : tail(tail_value), element_value(element_value) {}

    value element_value;
};

template<typename key>
struct getter {
template<typename value, typename tail>
static value get(const type_map<key,value,tail>& m) { return m.element_value; }
};


}  // namespace conv3

#endif // TYPE_MAP_H

