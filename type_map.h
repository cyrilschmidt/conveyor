#ifndef TYPE_MAP_H
#define TYPE_MAP_H

namespace conv {

struct empty_map {
};

template <typename key, typename value, typename t>
class type_map {
    typedef key key_type;
    typedef value value_type;
    typedef t tail_type;



private:
    value element_value;
    t tail_value;
};

}

#endif // TYPE_MAP_H

