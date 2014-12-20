#ifndef TYPE_MAP_H
#define TYPE_MAP_H

#include <boost/mpl/map.hpp>
#include <boost/mpl/not.hpp>
#include <type_traits>

namespace conv3 {

template<typename> struct getter;

template <typename key, typename value, typename tail>
struct type_map : tail {
    typedef key key_type;
    typedef value value_type;
    typedef tail tail_type;

    type_map(const value& element_value, const tail& tail_value)
        : tail(tail_value), element_value(element_value) {}

    value element_value;

    template<typename get_key> using get_result = typename
        boost::mpl::if_<std::is_same<get_key, key>,
                        value_type,
                        typename tail::template get_result<get_key>
                       >::type;


    template<typename inserted_key, typename inserted_value> using insert_result = typename
        boost::mpl::if_<std::is_same<inserted_key, key>,
                        type_map<key, inserted_value, tail>,
                        type_map<key,
                                 value,
                                 typename tail::template insert_result<inserted_key, inserted_value>
                                >
                       >::type;

};


template<typename inserted_key, typename inserted_value, typename map>
struct inserter {
    static typename map::template insert_result<inserted_key,inserted_value>
    insert(const inserted_value& v, const map& m) {
        return typename map::template insert_result<inserted_key,inserted_value>(m.element_value,
            inserter<inserted_key,inserted_value,typename map::tail_type>::insert(v, static_cast<typename map::tail_type const&>(m)));
    }
};

template<typename inserted_key, typename inserted_value, typename value, typename tail>
struct inserter<inserted_key, inserted_value, type_map<inserted_key, value, tail> > {
    static typename type_map<inserted_key, value, tail>::template insert_result<inserted_key,inserted_value>
    insert(const inserted_value& v, const type_map<inserted_key, value, tail>& m) {
        return type_map<inserted_key, inserted_value, tail>(v, static_cast<tail const&>(m));
    }
};

struct empty_map {
    template<typename key> using get_result = void;

    template<typename inserted_key, typename inserted_value> using insert_result =
        type_map<inserted_key, inserted_value, empty_map>;

    template<typename inserted_key, typename inserted_value>
    type_map<inserted_key, inserted_value, empty_map> insert(const inserted_value& inserted_element) const {
        return type_map<inserted_key, inserted_value, empty_map>(inserted_element, *this);
    }
};

template<typename inserted_key, typename inserted_value>
struct inserter<inserted_key, inserted_value, empty_map> {
    static type_map<inserted_key, inserted_value, empty_map>
    insert(const inserted_value& v, const empty_map& m) {
        return type_map<inserted_key, inserted_value, empty_map>(v, m);
    }
};


template<typename key>
struct at {
template<typename value, typename tail>
static const value& get(const type_map<key,value,tail>& m) { return m.element_value; }
};

template<typename key, typename map>
struct has_key {
typedef typename boost::mpl::if_<
    std::is_same<key, typename map::key_type>,
    boost::mpl::true_,
    typename has_key<key, typename map::tail_type>::type>::type type;
};

template<typename key>
struct has_key<key, empty_map> {
typedef boost::mpl::false_ type;
};

// Iterators
template<typename map>
struct map_iterator {
    map_iterator(map&) {}
};

template<typename key, typename value, typename tail>
struct map_iterator<type_map<key, value, tail> >{
    map_iterator(type_map<key, value, tail>& map) : map(map) {}
    typedef value value_type;
    value& operator *() { return map.element_value; }
    const value& operator *() const { return map.element_value; }

    map_iterator<tail> operator ++ () { return map_iterator<tail>(map); }
private:
    type_map<key, value, tail>& map;
};

template<typename map>
map_iterator<map> begin(map& m) { return map_iterator<map>(m); }

map_iterator<empty_map> end(empty_map& m) { return map_iterator<empty_map>(m); }

}  // namespace conv3

#endif // TYPE_MAP_H

