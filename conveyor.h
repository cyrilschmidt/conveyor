#ifndef CONVEYOR_H
#define CONVEYOR_H

#include <atomic>
#include <boost/mpl/is_sequence.hpp>
#include <boost/mpl/begin_end.hpp>
#include <boost/mpl/next_prior.hpp>
#include <boost/mpl/deref.hpp>
#include <boost/mpl/assert.hpp>
#include <boost/type_traits/is_same.hpp>
#include <cstring>

template <typename conveyor>
class conveyor_iterator;


template <typename Conveyor, typename Begin, typename End, bool>
struct min_barrier_impl
{
    static uint64_t execute(const Conveyor&, uint64_t value)
    {
        return value;
    }
};

template <typename Conveyor, typename Begin, typename End>
struct min_barrier_impl<Conveyor,Begin,End,false>
{
    static uint64_t execute(const Conveyor& conv, uint64_t)
    {
        typedef typename boost::mpl::deref<Begin>::type Item;
        typedef typename boost::mpl::next<Begin>::type Next;
        uint64_t value = conv.template get_barrier<Item::value>();
        return std::min(value,
                        min_barrier_impl<Conveyor,Next,End,boost::is_same<Next,End>::value>
                        ::execute(conv, value));
    }
};


template <typename entry, uint64_t length, size_t num_barriers>
class conveyor
{
public:
    typedef entry value_type;
    typedef conveyor_iterator<conveyor<value_type, length, num_barriers> > iterator;

    conveyor()
    {
        std::memset(barriers, 0, sizeof(barriers));
    }

    template <size_t barrier>
    uint64_t get_barrier() const
    {
        return barriers[barrier].index.load(std::memory_order_acquire);
    }
    uint64_t wrap_around(uint64_t index) const
    {
        return index + length;
    }
    template <size_t barrier>
    uint64_t move_barrier(uint64_t steps)
    {
        uint64_t new_value = barriers[barrier].index.load(std::memory_order_relaxed) + steps;
        barriers[barrier].index.store(new_value, std::memory_order_release);
        return new_value;
    }
    value_type& operator[](uint64_t index)
    {
        return entries[index % length];
    }
    const value_type& operator[](uint64_t index) const
    {
        return entries[index % length];
    }
    template <typename Sequence>
    uint64_t min_barrier()const
    {
        BOOST_MPL_ASSERT(( boost::mpl::is_sequence<Sequence> ));

        typedef conveyor<entry,length,num_barriers> Self;
        typedef typename boost::mpl::begin<Sequence>::type Begin;
        typedef typename boost::mpl::end<Sequence>::type End;
        return min_barrier_impl<Self,Begin,End,boost::is_same<Begin,End>::value>::execute(*this,0);
    }

private:
    static const uint64_t capacity = length;
    static const size_t   barrier_count = num_barriers;

    union barrier
    {
        std::atomic<uint64_t> index;
        char padding[64];
    };

    barrier barriers[barrier_count];
    entry entries[length];

    friend class conveyor_iterator<conveyor<value_type, capacity, barrier_count> >;
};


template <typename conveyor>
typename conveyor_iterator<conveyor>::difference_type operator - (const conveyor_iterator<conveyor>& lhs,
        const conveyor_iterator<conveyor>& rhs);

template <typename conveyor>
class conveyor_iterator : public std::random_access_iterator_tag
{
public:
    typedef typename conveyor::value_type value_type;
    typedef int64_t difference_type;
    typedef conveyor_iterator<conveyor> self;

    conveyor_iterator(conveyor& conv, uint64_t index)
        : conv(conv), index(index), offset(index % conv.capacity) {}

    self& operator++()
    {
        ++index;
        offset = index % conveyor::capacity;
        return *this;
    }

    self& operator+=(difference_type d)
    {
        index += d;
        offset = index % conveyor::capacity;
        return *this;
    }

    value_type& operator*()
    {
        return conv.entries[offset];
    }

private:
    conveyor& conv;
    uint64_t index;
    uint64_t offset;
    friend
    difference_type operator - <>(const conveyor_iterator<conveyor>& lhs,
                                  const conveyor_iterator<conveyor>& rhs);
};

template <typename conveyor>
typename conveyor_iterator<conveyor>::difference_type operator - (const conveyor_iterator<conveyor>& lhs,
        const conveyor_iterator<conveyor>& rhs)
{
    return lhs.index - rhs.index;
}

template <typename conveyor>
conveyor_iterator<conveyor> operator + (const conveyor_iterator<conveyor>& lhs,
                                        typename conveyor_iterator<conveyor>::difference_type rhs)
{
    conveyor_iterator<conveyor> result(lhs);
    return result += rhs;
}


template <typename conveyor, size_t barrier, typename sequence>
class producer
{
public:
    producer(conveyor& conv) : conv(conv) {}
    typedef typename conveyor::iterator iterator;
// Expected argument:
// uint64_t handler(conveyor::iterator begin, conveyor::iterator  end);
    template<class handler>
    void push(const handler& h)
    {
        uint64_t begin, end;

        do
        {
            //min_barrier<conveyor> f(conv);
            begin = conv.template get_barrier<barrier>();
            end = conv.wrap_around(conv.template min_barrier<sequence>());
            //rt_fold<sequence, min_barrier<conveyor>, uint64_t >(32535, f));
        }
        while (begin==end);   // conveyor is full

        // Invoke the handler to initialize the entries.
        // The handler returns the number of pushed entries.
        uint64_t count = h(typename conveyor::iterator(conv, begin),
                           typename conveyor::iterator(conv, end));
        conv.template move_barrier<barrier>(count);
    }
private:
    conveyor& conv;
};

template <typename conveyor, size_t barrier, typename sequence>
class consumer
{
public:
    consumer(conveyor& conv) : conv(conv) {}
    typedef typename conveyor::iterator iterator;
// Expected argument:
// size_t handler(conveyor_iterator begin, conveyor_iterator end);
    template<class handler>
    void take(const handler& h)
    {
        uint64_t begin, end;

        do
        {
//        min_barrier<conveyor> f(conv);
            begin = conv.template get_barrier<barrier>();
//        end = rt_fold<sequence, min_barrier<conveyor>, uint64_t >(32535, f);
            end = conv.template min_barrier<sequence>();
        }
        while (begin==end);   // nothing to consume yet

        // Invoke the handler to initialize the entries.
        // The handler returns the number of pushed entries.
        uint64_t count = h(typename conveyor::iterator(conv, begin),
                           typename conveyor::iterator(conv, end));
        conv.template move_barrier<barrier>(count);
    }
// Expected argument:
// size_t handler(cconveyor_iterator begin, conveyor_iterator end);
    template<class handler>
    void try_process(const handler& h)
    {
        uint64_t begin, end;
        begin = conv.template get_barrier<barrier>();
        end = conv.template min_barrier<sequence>();
        if(begin==end)  // nothing to consume yet
            return;

        // Invoke the handler to initialize the entries.
        // The handler returns the number of pushed entries.
        uint64_t count = h(typename conveyor::iterator(conv, begin),
                           typename conveyor::iterator(conv, end));
        conv.template move_barrier<barrier>(count);
    }
private:
    conveyor& conv;
};

#endif // CONVEYOR_H
