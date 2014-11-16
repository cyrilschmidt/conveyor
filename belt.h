#ifndef BELT_H
#define BELT_H

#include <tuple>
#include <boost/mpl/size.hpp>
#include <boost/mpl/vector.hpp>
#include <boost/mpl/transform.hpp>
#include <boost/mpl/placeholders.hpp>

namespace conv3 {

typedef int index_type;

namespace impl {

template <size_t index, typename iterator, typename end_iterator>
struct tuple_maker_impl : tuple_maker_impl<index+1, typename boost::mpl::next<iterator>::type, end_iterator> {
    typedef typename iterator::type value_type;
    value_type value;
};

template<size_t index>
struct getter {
template<typename iterator, typename end_iterator>
static typename tuple_maker_impl<index, iterator, end_iterator>::value_type&
get(tuple_maker_impl<index, iterator, end_iterator>& tmi) {
    return tmi.value;
}
template<typename iterator, typename end_iterator>
static typename tuple_maker_impl<index, iterator, end_iterator>::value_type const&
get(tuple_maker_impl<index, iterator, end_iterator> const& tmi) {
    return tmi.value;
}
};

template <size_t index, typename iterator>
struct tuple_maker_impl<index, iterator, iterator> {
};

template <typename sequence>
struct tuple_maker {
    typedef tuple_maker_impl<0, typename boost::mpl::begin<sequence>::type, typename boost::mpl::end<sequence>::type> type;
};

// Metafunction class that converts a type into an array of that type
template<size_t size>
struct add_extent {
    template<typename item>
    struct apply {
        typedef item type[size];
    };
};

} // namespace impl

template <typename belt>
class belt_iter_impl {};

template <size_t length, typename sequence>
class belt {
public:
    static_assert(boost::mpl::is_sequence<sequence>::value, "belt requires a sequence of types as template parameter");
    static const size_t size = length;
    index_type wrap_around(index_type index) const { return index+length; }
    template <typename workers_chain>
    void run(const workers_chain&);
private:
    typedef typename boost::mpl::transform<sequence, typename impl::add_extent<length> >::type array_sequence;
    typename impl::tuple_maker<array_sequence>::type data;
    friend class belt_iter_impl<belt<length, sequence> >;
};

template <typename belt_type>
int operator - (const belt_iter_impl<belt_type>& lhs,
                const belt_iter_impl<belt_type>& rhs);

template <size_t length, typename sequence>
class belt_iter_impl<belt<length, sequence> > {
public:
    belt_iter_impl(belt<length, sequence>* target, index_type index) : target(target), index(index) {}
    template<size_t value_index>
    typename boost::mpl::at<sequence, boost::mpl::int_<value_index> >::type &
        get() { return impl::getter<value_index>::get(target->data)[index%length]; }
//    template<size_t value_index>
//    typename std::tuple_element<value_index, typename belt<length, sequence>::value_type> const&
//        get() const { return target->data.get<value_index>[index]; }
    belt_iter_impl<belt<length, sequence> >& swap(belt_iter_impl<belt<length, sequence> >& other) {
        std::swap(target, other.target);
        std::swap(index, other.index);
        return *this;
    }
    belt_iter_impl<belt<length, sequence> >& operator ++() { ++index; return *this; }
    belt_iter_impl<belt<length, sequence> >& operator += (int offset) {
        index += offset;
        return *this;
    }
    bool operator < (const belt_iter_impl<belt<length, sequence> >& other) const { return index < other.index; }
private:
    belt<length, sequence>* target;
    index_type index;
    friend int operator - <>(const belt_iter_impl<belt<length, sequence> >& lhs,
                           const belt_iter_impl<belt<length, sequence> >& rhs);
};

template <typename belt_type>
int operator - (const belt_iter_impl<belt_type>& lhs,
                const belt_iter_impl<belt_type>& rhs) {
    return lhs.index - rhs.index;
}

template <typename belt_type>
class belt_iterator;

template <typename belt_type>
int operator - (const belt_iterator<belt_type>& lhs,
                const belt_iterator<belt_type>& rhs);

template <size_t length, typename sequence>
class belt_iterator<belt<length, sequence> > : public std::iterator<std::random_access_iterator_tag, belt_iter_impl<belt<length, sequence> > > {
public:
    belt_iterator(belt<length, sequence>& target, index_type index) : impl(&target, index) {}
    belt_iter_impl<belt<length, sequence> >& operator * () { return impl; }
    belt_iter_impl<belt<length, sequence> > const& operator * () const { return impl; }
    belt_iter_impl<belt<length, sequence> >* operator -> () { return &impl; }
    belt_iter_impl<belt<length, sequence> > const* operator -> () const { return &impl; }
    belt_iterator<belt<length, sequence> >& operator ++() { ++impl; return *this; }
    bool operator < (const belt_iterator<belt<length, sequence> >& other) const { return impl < other.impl; }
private:
    belt_iter_impl<belt<length, sequence> > impl;
    friend int operator - <>(const belt_iterator<belt<length, sequence> >& lhs,
                           const belt_iterator<belt<length, sequence> >& rhs);
};

template <typename belt_type>
int operator - (const belt_iterator<belt_type>& lhs,
                const belt_iterator<belt_type>& rhs) {
    return lhs.impl - rhs.impl;
}

} // namespace

#endif // BELT_H
