#ifndef LINQXX_H_
#define LINQXX_H_

#include <vector>

#include <boost/foreach.hpp>
#include <boost/function.hpp>
#include <boost/shared_ptr.hpp>

#if __cplusplus >= 202002L || (defined(_MSVC_LANG) && _MSVC_LANG >= 202002L)
#include <concepts>
#include <cstddef>
#include <iterator>
#include <optional>
#include <ranges>
#include <type_traits>
#include <utility>
#endif

namespace linqxx {

using std::vector;
using boost::shared_ptr;
using boost::function;

enum MutationMode {
    IMMUTABLE,  // leave the old container alone and create new ones
    IN_PLACE    // modify the container in place
};

// T is usually an STL container.
template<typename T, typename TPtr = shared_ptr<T> >
class DataSet {
  public:
    typedef T underlying_container_type;
    DataSet(TPtr);

    TPtr get();

    unsigned int count();
    DataSet<T> where(function<bool (typename T::value_type)> pred);

    // TODO: There is probably some way to get rid of the hard-coded
    // vector and instead use the same container type as T.
    template<typename S>
    DataSet<vector<S> > select(function<S (typename T::value_type)> sel);

    // Map is an alias of select.
    template<typename S>
    DataSet<vector<S> > map(function<S (typename T::value_type)> sel) {
        return select<S>(sel);
    }

  private:
    TPtr container_;
};

template<typename T, typename TPtr>
DataSet<T, TPtr>::DataSet(TPtr container) : container_(container) {}

template<typename T, typename TPtr>
TPtr DataSet<T, TPtr>::get() {
    return container_;
}

template<typename T, typename TPtr>
unsigned int DataSet<T, TPtr>::count() {
    return container_->size();
}

template<typename T, typename TPtr>
DataSet<T> DataSet<T, TPtr>::where(function<bool (typename T::value_type)> pred) {
    shared_ptr<T> new_container(new T());
    for (typename T::const_iterator i = container_->begin();
         i != container_->end(); ++i) {
        if (pred(*i)) {
            new_container->push_back(*i);
        }
    }
    return DataSet<T>(new_container);
}

template<typename T, typename TPtr>
template<typename S>
DataSet<vector<S> > DataSet<T, TPtr>::select(function<S (typename T::value_type)> sel) {
    shared_ptr<vector<S> > new_container(new vector<S>());
    for (typename T::const_iterator i = container_->begin();
         i != container_->end(); ++i) {
        new_container->push_back(sel(*i));
    }
    return DataSet<vector<S> >(new_container);
}

template<typename T>
DataSet<T> from(shared_ptr<T> source) {
    return DataSet<T>(source);
}

#if __cplusplus >= 202002L || (defined(_MSVC_LANG) && _MSVC_LANG >= 202002L)
// Keep the explicit pointer overload while preventing array-to-pointer decay
// during deduction, so a C array can use the range overload.
template<typename T>
DataSet<T, T*> from(std::type_identity_t<T>* source) {
    return DataSet<T, T*>(source);
}

template<typename Pointer>
    requires std::is_pointer_v<std::remove_reference_t<Pointer>>
auto from(Pointer&& source) {
    return from<std::remove_pointer_t<std::remove_reference_t<Pointer>>>(source);
}

namespace detail {

template<std::ranges::input_range View>
class TakeView : public std::ranges::view_interface<TakeView<View>> {
    class Iterator {
      public:
        using iterator_concept = std::input_iterator_tag;
        using value_type = std::ranges::range_value_t<View>;
        using difference_type = std::ranges::range_difference_t<View>;

        Iterator() = default;
        Iterator(View& base, std::size_t count)
            : current_(std::ranges::begin(base)), end_(std::ranges::end(base)),
              remaining_(count) {}

        decltype(auto) operator*() const { return **current_; }

        Iterator& operator++() {
            // Advancing a filter can evaluate its predicate. Once the quota is
            // reached, stop without asking the underlying view for another item.
            if (--remaining_ != 0) {
                ++*current_;
            }
            return *this;
        }

        void operator++(int) { ++*this; }

        bool operator==(std::default_sentinel_t) const {
            return remaining_ == 0 || *current_ == end_;
        }

      private:
        std::optional<std::ranges::iterator_t<View>> current_;
        std::ranges::sentinel_t<View> end_{};
        std::size_t remaining_ = 0;
    };

  public:
    TakeView(View base, std::size_t count)
        : base_(std::move(base)), count_(count) {}

    auto begin() {
        return count_ == 0 ? Iterator{} : Iterator(base_, count_);
    }

    auto end() const { return std::default_sentinel; }

  private:
    View base_;
    std::size_t count_;
};

template<std::ranges::view View>
class Query : public std::ranges::view_interface<Query<View>> {
  public:
    explicit Query(View base) : base_(std::move(base)) {}

    auto begin() { return std::ranges::begin(base_); }
    auto end() { return std::ranges::end(base_); }

    template<typename Predicate>
    auto where(Predicate pred) && {
        auto filtered = std::views::filter(std::move(base_), std::move(pred));
        return Query<decltype(filtered)>(std::move(filtered));
    }

    template<typename Predicate>
    auto where(Predicate pred) const & requires std::copy_constructible<View> {
        return Query(base_).where(std::move(pred));
    }

    template<typename Selector>
    auto select(Selector sel) && {
        auto transformed = std::views::transform(std::move(base_), std::move(sel));
        return Query<decltype(transformed)>(std::move(transformed));
    }

    template<typename Selector>
    auto select(Selector sel) const & requires std::copy_constructible<View> {
        return Query(base_).select(std::move(sel));
    }

    auto take(std::size_t count) && {
        return Query<TakeView<View>>(TakeView<View>(std::move(base_), count));
    }

    auto take(std::size_t count) const & requires std::copy_constructible<View> {
        return Query(base_).take(count);
    }

    auto to_vector() {
        vector<std::ranges::range_value_t<View>> result;
        for (auto&& value : base_) {
            result.emplace_back(std::forward<decltype(value)>(value));
        }
        return result;
    }

  private:
    View base_;
};

}  // namespace detail

template<std::ranges::input_range Range>
    requires std::is_lvalue_reference_v<Range> || std::ranges::viewable_range<Range>
auto from(Range&& source) {
    if constexpr (std::is_lvalue_reference_v<Range>) {
        return detail::Query(std::ranges::ref_view(source));
    } else {
        return detail::Query(std::views::all(std::forward<Range>(source)));
    }
}
#else
template<typename T>
DataSet<T, T*> from(T* source) {
    return DataSet<T, T*>(source);
}
#endif

template<typename T>
class Inserter {
  public:
    Inserter(const T& data_set) : data_set_(data_set) {}

    template<typename S>
    S into(S target, MutationMode mode = IMMUTABLE);
  private:
    T data_set_;
};

template<typename T>
template<typename S>
S Inserter<T>::into(S target, MutationMode mode) {
    shared_ptr<typename S::underlying_container_type> target_container;
    shared_ptr<typename T::underlying_container_type> source_container = data_set_.get();
    if (mode == IMMUTABLE) {
        target_container.reset(new typename S::underlying_container_type);
        *target_container = *(target.get());
    } else {
        target_container = target.get();
    }
    typename T::underlying_container_type::const_iterator it;
    for (it = source_container->begin(); it != source_container->end(); ++it) {
        target_container->push_back(*it);
    }
    return from(target_container);
}

//template<typename T>
//Inserter<T> insert(T data_set);

template<typename C>
Inserter<DataSet<C> > insert(DataSet<C> data_set) {
    return Inserter<DataSet<C> >(data_set);
}

}  // namespace linqxx

#define LX_ATTR(A) &_1 ->* &(A)

#endif  // LINQXX_H_
