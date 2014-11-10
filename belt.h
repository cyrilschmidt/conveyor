#ifndef BELT_H
#define BELT_H

#include <tuple>
#include <boost/mpl/size.hpp>
#include <boost/mpl/vector.hpp>

namespace conv3 {

typedef int index_type;

template <typename sequence, typename iterator, size_t sequence_length>
struct tuple_maker_impl {
    typedef tuple_maker_impl<sequence, typename boost::mpl::next<iterator>::type, sequence_length-1> next;
    typedef decltype (std::tuple_cat(std::make_tuple(typename iterator::type()),typename next::type())) type;
};

template <typename sequence, typename iterator>
struct tuple_maker_impl<sequence, iterator, 0> {
    typedef std::tuple<typename iterator::type> type;
};

template <typename sequence>
struct tuple_maker {
    typedef typename tuple_maker_impl<sequence, typename boost::mpl::begin<sequence>::type, boost::mpl::size<sequence>::value-1>::type type;
};

template <size_t length, typename sequence>
class belt {
public:
    static const size_t size = length;
    typedef int value_type;
    value_type& operator [] (index_type index) { return data[index%length]; }
    index_type wrap_around(index_type index) const { return index+length; }
private:
    typename tuple_maker<sequence>::type data[length];
};

void g() {

    belt<10, boost::mpl::vector<int, long, double> > b;

}

} // namespace

#endif // BELT_H
