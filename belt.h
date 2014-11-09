#ifndef BELT_H
#define BELT_H

namespace conv3 {

typedef int index_type;

template <size_t length, typename type>
class belt {
public:
    static const size_t size = length;
    typedef type value_type;
    type& operator [] (index_type index) { return data[index%length]; }
    index_type wrap_around(index_type index) const { return index+length; }
private:
    type data[length];
};

} // namespace

#endif // BELT_H
