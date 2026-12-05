#pragma once
#include <cstdint>
#include <optional>

namespace meshable::pager_gauge {
// BQ27220 standard data commands (TI SLUUBD4A, chapter 2).
// Read-only host contract. No physical bus, gauge configuration or charger control.
inline constexpr std::uint8_t battery_status = 0x0a, operation_status = 0x3a;
inline constexpr std::uint8_t voltage = 0x08, current = 0x0c, temperature = 0x06;
inline constexpr std::uint8_t remaining = 0x10, full = 0x12, time_empty = 0x16, time_full = 0x18, soc = 0x2c;
class WordReader {
public:
    virtual ~WordReader() = default;
    // Return exactly two bytes, low then high, from a standard command.
    virtual bool read(std::uint8_t command, std::uint8_t& low, std::uint8_t& high) noexcept = 0;
};
struct Snapshot {
    std::uint16_t millivolts{}, remaining_mah{}, full_mah{}, gauge_deci_kelvin{};
    std::int32_t milliamps{};
    std::uint8_t percent{};
    std::optional<std::uint16_t> minutes_to_empty, minutes_to_full;
    std::uint16_t status{};
    bool charge_inhibited() const noexcept { return (status & 0x0100U) != 0; }
    bool shutdown_requested() const noexcept { return (status & 0x0002U) != 0; }
    bool overtemperature() const noexcept { return (status & 0x0c00U) != 0; }
};
enum class Error { none, io, not_ready, invalid_value, status_changed };
struct Reading { Error error; std::optional<Snapshot> sample; };
constexpr std::int32_t signed_word(std::uint16_t word) noexcept {
    return word < 0x8000U ? word : static_cast<std::int32_t>(word) - 65536;
}
inline bool word(WordReader& reader, std::uint8_t command, std::uint16_t& out) noexcept {
    std::uint8_t low{}, high{};
    if (!reader.read(command, low, high)) return false;
    out = static_cast<std::uint16_t>(low | (static_cast<unsigned>(high) << 8U));
    return true;
}
constexpr bool ready(std::uint16_t battery, std::uint16_t operation) noexcept {
    // BATTPRES, INITCOMP; reject CFGUPDATE and CALMD.
    return (battery & 0x0008U) && (operation & 0x0020U) && !(operation & 0x0401U);
}
inline Reading read_snapshot(WordReader& reader) noexcept {
    std::uint16_t before{}, op{}, after{}, op_after{}, percent{}, raw_current{}, empty{}, filled{};
    Snapshot s{};
    if (!word(reader, battery_status, before) || !word(reader, operation_status, op)) return {Error::io, {}};
    if (!ready(before, op)) return {Error::not_ready, {}};
    if (!word(reader, voltage, s.millivolts) || !word(reader, current, raw_current) ||
        !word(reader, temperature, s.gauge_deci_kelvin) || !word(reader, remaining, s.remaining_mah) ||
        !word(reader, full, s.full_mah) || !word(reader, soc, percent) ||
        !word(reader, time_empty, empty) || !word(reader, time_full, filled) ||
        !word(reader, battery_status, after) || !word(reader, operation_status, op_after)) return {Error::io, {}};
    if (!ready(after, op_after)) return {Error::not_ready, {}};
    // Conservative: any status change invalidates this non-atomic sample.
    if (before != after || op != op_after) return {Error::status_changed, {}};
    if (percent > 100 || s.millivolts == 0 || s.millivolts > 6000 ||
        s.gauge_deci_kelvin == 0 || s.gauge_deci_kelvin == 0xffffU ||
        s.full_mah == 0 || s.remaining_mah > s.full_mah) return {Error::invalid_value, {}};
    s.percent = static_cast<std::uint8_t>(percent);
    s.milliamps = signed_word(raw_current);
    s.status = after;
    if (empty != 0xffffU) s.minutes_to_empty = empty;
    if (filled != 0xffffU) s.minutes_to_full = filled;
    return {Error::none, s};
}
} // namespace meshable::pager_gauge
