#include <cstdint>

template <std::size_t N>
class SaturatingCounter {
   public:
    using value_type = std::uint16_t;
    static_assert(N <= 14, "too many bits");

   private:
    value_type m_value;

    [[nodiscard]] static constexpr value_type sat_add(value_type a,
                                                      value_type b) noexcept {
        value_type c = a + b;
        return c > max() ? max() : c;
    }

    [[nodiscard]] static constexpr value_type sat_sub(value_type a,
                                                      value_type b) noexcept {
        return b > a ? min() : a - b;
    }

   public:
    constexpr SaturatingCounter() : m_value(0) {}
    constexpr SaturatingCounter(value_type value)
        : m_value(sat_add(value, 0)) {}

    [[nodiscard]] constexpr operator value_type() const noexcept {
        return m_value;
    }

    void operator+=(value_type value) noexcept {
        m_value = sat_add(m_value, value);
    }
    void operator-=(value_type value) noexcept {
        m_value = sat_sub(m_value, value);
    }
    void operator++() noexcept { *this += 1; }
    void operator--() noexcept { *this -= 1; }

    [[nodiscard]] constexpr value_type value() const noexcept {
        return m_value;
    }

    [[nodiscard]] static constexpr value_type max() noexcept {
        return (1 << N) - 1;
    }
    [[nodiscard]] static constexpr value_type min() noexcept { return 0; }
};
