#ifndef HLIST_H
#define HLIST_H

namespace conv {

struct nhull {};

template <typename h, typename t>
struct hlist {
    typedef h head_type;
    typedef t tail_type;
};

}

#endif // HLIST_H
