#pragma once
#include "number_object.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <locale>
#include <optional>
#include <sstream>
#include <string>

namespace TaskVariant {
using std::string;

inline constexpr std::array<const char*, 4> names{
    "объем_продукции", "численность_персонала",
    "отработанные_часы", "базовый_период"
};
struct Input {
    double volume{}, staff{}, hours{}, base{};
    string error;
};
struct Output {
    double per_worker{}, hours_per_unit{};
    std::optional<string> growth;
};

inline Input parse(const string& body) {
    Input in;
    std::array<double*, 4> values{&in.volume, &in.staff, &in.hours, &in.base};
    std::array<bool, 4> seen{};
    NumericJson::Reader r(body);
    auto fail = [&](const string& text) { in.error = text; return in; };
    if (!r.take('{')) return fail("Ожидается объект JSON.");
    if (!r.take('}')) {
        do {
            string key;
            if (!r.key(key) || !r.take(':')) return fail("Ошибка записи поля JSON.");
            auto it = std::find(names.begin(), names.end(), key);
            if (it == names.end()) return fail("Неизвестное поле.");
            auto i = static_cast<std::size_t>(it - names.begin());
            if (seen[i]) return fail("Повтор поля: " + key);
            if (!r.number(*values[i])) return fail("Ожидается конечное число: " + key);
            seen[i] = true;
        } while (r.take(','));
        if (!r.take('}')) return fail("Ошибка разделителя или конца объекта.");
    }
    if (!r.end()) return fail("После объекта есть лишние данные.");
    for (std::size_t i = 0; i < names.size(); ++i)
        if (!seen[i]) return fail(string("Пропущено поле: ") + names[i]);
    return in;
}

inline string validate(const Input& in) {
    if (!in.error.empty()) return in.error;
    auto between = [](double x, double a, double b) { return x >= a && x <= b; };
    if (!between(in.volume, 1, 1e12)) return "Объём выпуска вне диапазона [1, 10^12].";
    if (!between(in.staff, 1, 1e6)) return "Численность вне диапазона [1, 10^6].";
    if (!between(in.hours, 1, 1e9)) return "Человеко-часы вне диапазона [1, 10^9].";
    if (!between(in.base, 0, 1e12)) return "Базовая выработка вне диапазона [0, 10^12].";
    return {};
}

inline string format(long double x, int precision, bool scientific = false) {
    std::ostringstream s;
    s.imbue(std::locale::classic());
    s << (scientific ? std::scientific : std::fixed) << std::setprecision(precision) << x;
    return s.str();
}

inline string growth_percent(long double current, long double base) {
    long double rate = ((current - base) / base) * 100;
    if (std::isfinite(rate)) {
        if (std::abs(rate) < 0.005L) rate = 0;
        return format(rate, 2, std::abs(rate) >= 1e15L);
    }
    // Для очень малой положительной базы результат может превышать предел double.
    long double log_rate = std::log10(current) - std::log10(base) + 2;
    int exponent = static_cast<int>(std::floor(log_rate));
    long double mantissa = std::pow(10.0L, log_rate - exponent);
    if (mantissa >= 9.995L) { mantissa = 1; ++exponent; }
    return format(mantissa, 2) + "e+" + std::to_string(exponent);
}

inline Output calculate(const Input& in) {
    Output out{in.volume / in.staff, in.hours / in.volume, std::nullopt};
    if (in.base > 0) out.growth = growth_percent(out.per_worker, in.base);
    return out;
}

inline string intensity_text(double hours_per_unit) {
    if (hours_per_unit < 1e-5) return format(hours_per_unit, 2, true);
    string text = format(hours_per_unit, 5);
    while (text.back() == '0') text.pop_back();
    if (text.back() == '.') text.pop_back();
    return text;
}

inline string to_json(const Output& out) {
    const auto w = format(out.per_worker, 2, out.per_worker < 0.005);
    const auto t = intensity_text(out.hours_per_unit);
    const auto g = out.growth ? *out.growth + "%" : "не определяется (нулевая база)";
    return "{\"выработка\":\"Выработка на worker: " + w +
           "\",\"трудоемкость\":\"Трудоемкость: " + t +
           "\",\"рост_производительности\":\"Рост производительности: " + g + "\"}";
}
}
