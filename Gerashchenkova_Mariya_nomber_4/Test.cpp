#include <string>
#include <utility>
#include <type_traits>
#include <stdexcept>
#include <cassert>
#include <iostream>


namespace tx
{
    template <class Tag, class Value>
    struct operation
    {
        Value value;

        template <class T>
        bool apply(T& obj) const noexcept
        {
            try
            {
                return set_field(obj, Tag{}, value);
            }
            catch (...)
            {
                return false;
            }
        }
    };

    template <class Tag>
    struct field
    {
        template <class V>
        operation<Tag, std::decay_t<V>> operator=(V&& v) const
        {
            return operation<Tag, std::decay_t<V>>{ std::forward<V>(v) };
        }
    };

    namespace detail
    {
        template <class T>
        constexpr bool is_copyable_v =
            std::is_copy_constructible<T>::value &&
            std::is_copy_assignable<T>::value;

        template <class T>
        auto test_swappable(int) -> decltype(
            (void)std::swap(std::declval<T&>(), std::declval<T&>()),
            std::true_type{}
        );

        template <class T>
        std::false_type test_swappable(...);

        template <class T>
        constexpr bool is_swappable_v = decltype(test_swappable<T>(0))::value;

        template <class T>
        constexpr bool swap_noexcept_v =
            noexcept(std::swap(std::declval<T&>(), std::declval<T&>()));

        template <class T>
        bool commit(T& target, T& temp) noexcept
        {
            try
            {
                if constexpr (is_swappable_v<T> && swap_noexcept_v<T>)
                {
                    std::swap(target, temp);
                    return true;
                }
                else
                {
                    target = std::move(temp);
                    return true;
                }
            }
            catch (...)
            {
                return false;
            }
        }
    } 

    template <class T>
    class changer
    {
    public:
        explicit changer(T& target) : target_(target)
        {
            static_assert(
                detail::is_copyable_v<T>,
                "tx::atomic_change_to: object type must be copyable"
            );
        }

        template <class... Ops>
        bool operator()(Ops&&... ops) noexcept
        {
            T temp = target_;

            bool ok = true;
            ((ok = ok && ops.apply(temp)), ...);

            if (!ok)
                return false; 

            return detail::commit(target_, temp);
        }

    private:
        T& target_;
    };

    template <class T>
    changer<T> atomic_change_to(T& obj) noexcept
    {
        return changer<T>(obj);
    }
} 

struct Record
{
    bool setName(const std::string& str)
    {
        if (str.empty())
            return false;
        name_ = str;
        return true;
    }

    void age(int value)
    {
        if (value < 0)
            throw std::runtime_error("age < 0");
        age_ = value;
    }

    std::string position;

    const std::string& getName() const { return name_; }
    int getAge() const { return age_; }

private:
    int age_ = 0;
    std::string name_;
};


struct name_t {};
struct age_t {};
struct position_t {};

inline constexpr tx::field<name_t> name{};
inline constexpr tx::field<age_t> age{};
inline constexpr tx::field<position_t> position{};


inline bool set_field(Record& r, name_t, const std::string& v)
{
    return r.setName(v);
}

inline bool set_field(Record& r, age_t, int v)
{
    try
    {
        r.age(v);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

inline bool set_field(Record& r, position_t, const std::string& v)
{
    r.position = v;
    return true;
}


int main()
{
    Record person;

    // Успешная транзакция
    bool ok1 = tx::atomic_change_to(person)(
        name = std::string("Vasya"),
        age = 22,
        position = std::string("Best Developer")
    );

    assert(ok1);
    assert(person.getName() == "Vasya");
    assert(person.getAge() == 22);
    assert(person.position == "Best Developer");

    // Сохраняем состояние
    std::string savedName = person.getName();
    int savedAge = person.getAge();
    std::string savedPos = person.position;

    // Провал
    bool ok2 = tx::atomic_change_to(person)(
        name = std::string(""),
        age = 10,
        position = std::string("X")
    );

    assert(!ok2);
    assert(person.getName() == savedName);
    assert(person.getAge() == savedAge);
    assert(person.position == savedPos);

    // Провал (исключение)
    bool ok3 = tx::atomic_change_to(person)(
        name = std::string("Petya"),
        age = -5,
        position = std::string("Y")
    );

    assert(!ok3);
    assert(person.getName() == savedName);
    assert(person.getAge() == savedAge);
    assert(person.position == savedPos);

    std::cout << "All tests passed.\n";
    return 0;
}
