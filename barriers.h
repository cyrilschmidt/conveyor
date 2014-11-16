#ifndef BARRIERS_H
#define BARRIERS_H

namespace conv3 {

template<size_t count>
struct barriers {
    static const size_t size = count;
    size_t value[count];
    barriers<count>& operator += (size_t new_barrier) {
        for (size_t &v: value) { v += new_barrier; }
        return *this;
    }
};

}

#endif // BARRIERS_H

