#include <tuple>
#include <utility>
#include <functional>
#include <type_traits>

namespace tx
{
    template <class T, class... Fs>
    class pipeline
    {
    public:
        template <class U>
        explicit pipeline(U&& value)
            : value_(std::forward<U>(value))
        {}

        pipeline(T value, std::tuple<Fs...> steps)
            : value_(std::move(value)), steps_(std::move(steps))
        {}

        pipeline(const pipeline&) = delete;
        pipeline& operator=(const pipeline&) = delete;

        pipeline(pipeline&& other) noexcept
            : value_(std::move(other.value_))
            , steps_(std::move(other.steps_))
            , executed_(other.executed_)
        {
            other.executed_ = true;
        }

        pipeline& operator=(pipeline&& other) noexcept
        {
            if (this != &other)
            {
                value_ = std::move(other.value_);
                steps_ = std::move(other.steps_);
                executed_ = other.executed_;
                other.executed_ = true;
            }
            return *this;
        }

        ~pipeline() noexcept
        {
            if (!executed_)
            {
                try { (void)run_impl(value_); }
                catch (...) {}
            }
        }

        void operator()()
        {
            executed_ = true;
            (void)run_impl(value_);
        }

        template <class F>
        auto then(F&& f) &&
        {
            auto newSteps = std::tuple_cat(
                std::move(steps_),
                std::tuple<std::decay_t<F>>(std::forward<F>(f))
            );
            return pipeline<T, Fs..., std::decay_t<F>>(std::move(value_), std::move(newSteps));
        }

    private:
        T value_;
        std::tuple<Fs...> steps_{};
        bool executed_ = false;

        template <class X, class F>
        static decltype(auto) apply_one(X&& x, F&& f)
        {
            return std::invoke(std::forward<F>(f), std::forward<X>(x));
        }

        template <std::size_t I = 0, class X>
        decltype(auto) run_impl(X&& x)
        {
            if constexpr (I == sizeof...(Fs))
            {
                return std::forward<X>(x);
            }
            else
            {
                auto& f = std::get<I>(steps_);

                if constexpr (std::is_void_v<decltype(apply_one(std::forward<X>(x), f))>)
                {
                    apply_one(std::forward<X>(x), f);
                    return;
                }
                else
                {
                    auto y = apply_one(std::forward<X>(x), f);
                    return run_impl<I + 1>(std::move(y));
                }
            }
        }
    };

    template <class X, class F>
    auto operator|(X&& x, F&& f)
    {
        pipeline<std::decay_t<X>> p(std::forward<X>(x));
        return std::move(p).then(std::forward<F>(f));
    }

    template <class T, class... Fs, class F>
    auto operator|(pipeline<T, Fs...>&& p, F&& f)
    {
        return std::move(p).then(std::forward<F>(f));
    }
}

#include <iostream>
#include <string>
#include <ranges>

int main()
{
    using namespace tx;

    std::string str = "Hello World!";

    auto pipeline = str
        | std::ranges::size
        | [](auto x) { return x * 2; }
        | [](auto x) { std::cout << x; };

    pipeline();   

    std::cout << "\n";

    str | std::ranges::size
        | [](auto x) { return x * 2; }
        | [](auto x) { std::cout << x; };

    std::cout << "\n";
}
