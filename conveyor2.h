#ifndef CONVEYOR2_H
#define CONVEYOR2_H

#include <atomic>
#include <boost/mpl/is_sequence.hpp>
#include <boost/mpl/begin_end.hpp>
#include <boost/mpl/next_prior.hpp>
#include <boost/mpl/deref.hpp>
#include <boost/mpl/assert.hpp>
#include <boost/type_traits/is_same.hpp>
#include <cstring>

namespace conv {

template <typename belt>
class belt_iterator;


template <typename belt, typename begin, typename end, bool>
struct min_barrier_impl
{
    static uint64_t execute(const belt&, uint64_t value)
    {
        return value;
    }
};

template <typename belt, typename begin, typename end>
struct min_barrier_impl<belt,begin,end,false>
{
    static uint64_t execute(const belt& b, uint64_t)
    {
        typedef typename boost::mpl::deref<begin>::type item;
        typedef typename boost::mpl::next<begin>::type next;
        uint64_t value = b.template get_barrier<item::value>();
        return std::min(value,
                        min_barrier_impl<belt,next,end,boost::is_same<next,end>::value>
                        ::execute(b, value));
    }
};


template <typename entry, uint64_t length, size_t num_barriers>
class belt
{
public:
    typedef entry value_type;
    typedef belt_iterator<belt<value_type, length, num_barriers> > iterator;

    belt()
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
    template <typename sequence>
    uint64_t min_barrier()const
    {
        BOOST_MPL_ASSERT(( boost::mpl::is_sequence<sequence> ));

        typedef belt<entry,length,num_barriers> self;
        typedef typename boost::mpl::begin<sequence>::type begin;
        typedef typename boost::mpl::end<sequence>::type end;
        return min_barrier_impl<self,begin,end,boost::is_same<begin,end>::value>::execute(*this,0);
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

    friend class belt_iterator<belt<value_type, capacity, barrier_count> >;
};


template <typename belt>
typename belt_iterator<belt>::difference_type operator - (const belt_iterator<belt>& lhs,
        const belt_iterator<belt>& rhs);

template <typename belt>
class belt_iterator : public std::random_access_iterator_tag
{
public:
    typedef typename belt::value_type value_type;
    typedef int64_t difference_type;
    typedef belt_iterator<belt> self;

    belt_iterator(belt& conv, uint64_t index)
        : conv(conv), index(index), offset(index % conv.capacity) {}

    self& operator++()
    {
        ++index;
        offset = index % belt::capacity;
        return *this;
    }

    self& operator+=(difference_type d)
    {
        index += d;
        offset = index % belt::capacity;
        return *this;
    }

    value_type& operator*()
    {
        return conv.entries[offset];
    }

private:
    belt& conv;
    uint64_t index;
    uint64_t offset;
    friend
    difference_type operator - <>(const belt_iterator<belt>& lhs,
                                  const belt_iterator<belt>& rhs);
};

template <typename belt>
typename belt_iterator<belt>::difference_type operator - (const belt_iterator<belt>& lhs,
        const belt_iterator<belt>& rhs)
{
    return lhs.index - rhs.index;
}

template <typename belt>
belt_iterator<belt> operator + (const belt_iterator<belt>& lhs,
                                        typename belt_iterator<belt>::difference_type rhs)
{
    belt_iterator<belt> result(lhs);
    return result += rhs;
}


template <typename belt, size_t barrier, typename sequence>
class producer
{
public:
    producer(belt& conv) : conv(conv) {}
    typedef typename belt::iterator iterator;
// Expected argument:
// uint64_t handler(belt::iterator begin, belt::iterator  end);
    template<class handler>
    void push(const handler& h)
    {
        uint64_t begin, end;

        do
        {
            //min_barrier<belt> f(conv);
            begin = conv.template get_barrier<barrier>();
            end = conv.wrap_around(conv.template min_barrier<sequence>());
            //rt_fold<sequence, min_barrier<belt>, uint64_t >(32535, f));
        }
        while (begin==end);   // belt is full

        // Invoke the handler to initialize the entries.
        // The handler returns the number of pushed entries.
        uint64_t count = h(typename belt::iterator(conv, begin),
                           typename belt::iterator(conv, end));
        conv.template move_barrier<barrier>(count);
    }
private:
    belt& conv;
};

// This class only holds a handler and maybe a thread Id
template <typename handler>
class worker
{
public:
    worker(handler h) : h(h), thread_id(0), has_thread_id(false) {}
    worker(handler h, size_t thread_id) : h(h), thread_id(thread_id), has_thread_id(true) {}
    typedef boost::mpl::vector_c<size_t,0> barriers;
private:
    handler h;
    size_t thread_id;
    bool has_thread_id;
};

// get_barriers
// remap_barriers(size_t first)
// wait_barriers(vector_c barriers, bool wrap_around)

// Sequential execution of two workers
template <typename left, typename right>
class seq
{
public:
private:
};

template <typename belt, size_t barrier, typename sequence>
class consumer
{
public:
    consumer(belt& conv) : conv(conv) {}
    typedef typename belt::iterator iterator;
// Expected argument:
// size_t handler(belt_iterator begin, belt_iterator end);
    template<class handler>
    void take(const handler& h)
    {
        uint64_t begin, end;

        do
        {
//        min_barrier<belt> f(conv);
            begin = conv.template get_barrier<barrier>();
//        end = rt_fold<sequence, min_barrier<belt>, uint64_t >(32535, f);
            end = conv.template min_barrier<sequence>();
        }
        while (begin==end);   // nothing to consume yet

        // Invoke the handler to initialize the entries.
        // The handler returns the number of pushed entries.
        uint64_t count = h(typename belt::iterator(conv, begin),
                           typename belt::iterator(conv, end));
        conv.template move_barrier<barrier>(count);
    }
// Expected argument:
// size_t handler(cbelt_iterator begin, belt_iterator end);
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
        uint64_t count = h(typename belt::iterator(conv, begin),
                           typename belt::iterator(conv, end));
        conv.template move_barrier<barrier>(count);
    }
private:
    belt& conv;
};

}

#endif // CONVEYOR2_H
