#include "Core/Script/ScriptTextFormat.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <span>
#include <string_view>

#if defined(__APPLE__)
    #include <xlocale.h>
#else
    #include <locale.h>
    #include <memory>
#endif

static void putText(FormatOutput& output, std::string_view text)
{
    for (const char character : text) {
        if (output.size > 0 && output.written + 1 < output.size) {
            output.buffer[output.written] = character;
        }

        ++output.written;
    }
}

static void putRepeated(FormatOutput& output, char character, std::size_t count)
{
    const std::string_view one(&character, 1);

    for (std::size_t index = 0; index < count; ++index) {
        putText(output, one);
    }
}

static void putField(FormatOutput& output, const FormatSpec& spec, std::string_view prefix, std::string_view body)
{
    const std::size_t fieldLength = prefix.size() + body.size();
    const std::size_t width       = static_cast<std::size_t>(spec.width);

    std::size_t padding = 0;

    if (width > fieldLength) {
        padding = width - fieldLength;
    }

    if (! spec.leftAlign && ! spec.zeroPad) {
        putRepeated(output, ' ', padding);
    }

    putText(output, prefix);

    if (! spec.leftAlign && spec.zeroPad) {
        putRepeated(output, '0', padding);
    }

    putText(output, body);

    if (spec.leftAlign) {
        putRepeated(output, ' ', padding);
    }
}

static void raiseCase(char* first, char* last)
{
    constexpr char caseDistance = 'a' - 'A';

    for (char* character = first; character != last; ++character) {
        if (*character >= 'a' && *character <= 'z') {
            *character = static_cast<char>(*character - caseDistance);
        }
    }
}

static const char* parseNumber(const char* cursor, int& number)
{
    number = 0;

    while (*cursor >= '0' && *cursor <= '9') {
        number = number * 10 + (*cursor - '0');

        ++cursor;
    }

    return cursor;
}

static const char* parseSpec(const char* cursor, FormatSpec& spec, va_list* arguments)
{
    for (bool readingFlags = true; readingFlags; ) {
        switch (*cursor) {
            case '-': spec.leftAlign = true; ++cursor; break;
            case '0': spec.zeroPad   = true; ++cursor; break;
            case '+': spec.plusSign  = true; ++cursor; break;
            case ' ': spec.spaceSign = true; ++cursor; break;
            case '#': spec.alternate = true; ++cursor; break;
            default:  readingFlags   = false;          break;
        }
    }

    if (*cursor == '*') {
        spec.width = va_arg(*arguments, int);

        ++cursor;
    }
    else {
        cursor = parseNumber(cursor, spec.width);
    }

    if (spec.width < 0) {
        spec.leftAlign = true;
        spec.width     = -spec.width;
    }

    if (*cursor == '.' && cursor[1] == '*') {
        spec.precision = std::max(va_arg(*arguments, int), -1);

        cursor += 2;
    }
    else if (*cursor == '.') {
        cursor = parseNumber(cursor + 1, spec.precision);
    }

    if (std::string_view("hlzjtL").find(*cursor) != std::string_view::npos) {
        spec.length = *cursor++;
    }

    if (spec.length == 'h' && *cursor == 'h') {
        spec.length = 'H';

        ++cursor;
    }

    if (spec.length == 'l' && *cursor == 'l') {
        spec.length = 'q';

        ++cursor;
    }

    spec.conversion = *cursor;

    if (*cursor != '\0') {
        ++cursor;
    }

    return cursor;
}

static long long readSigned(const FormatSpec& spec, va_list* arguments)
{
    switch (spec.length) {
        case 'H': return static_cast<signed char>(va_arg(*arguments, int));
        case 'h': return static_cast<short>(va_arg(*arguments, int));
        case 'l': return va_arg(*arguments, long);
        case 'q': return va_arg(*arguments, long long);
        case 'j': return va_arg(*arguments, std::intmax_t);
        case 'z': return va_arg(*arguments, std::ptrdiff_t);
        case 't': return va_arg(*arguments, std::ptrdiff_t);
        default:  return va_arg(*arguments, int);
    }
}

static unsigned long long readUnsigned(const FormatSpec& spec, va_list* arguments)
{
    switch (spec.length) {
        case 'H': return static_cast<unsigned char>(va_arg(*arguments, unsigned int));
        case 'h': return static_cast<unsigned short>(va_arg(*arguments, unsigned int));
        case 'l': return va_arg(*arguments, unsigned long);
        case 'q': return va_arg(*arguments, unsigned long long);
        case 'j': return va_arg(*arguments, std::uintmax_t);
        case 'z': return va_arg(*arguments, std::size_t);
        case 't': return static_cast<unsigned long long>(va_arg(*arguments, std::ptrdiff_t));
        default:  return va_arg(*arguments, unsigned int);
    }
}

static void writeInteger(FormatOutput& output, const FormatSpec& spec, unsigned long long magnitude, std::string_view sign)
{
    constexpr std::size_t bodyCapacity = 128;

    const bool octal       = spec.conversion == 'o';
    const bool hexadecimal = spec.conversion == 'x' || spec.conversion == 'X' || spec.conversion == 'p';
    const bool upper       = spec.conversion == 'X';
    const bool hexPrefix   = spec.conversion == 'p' || (spec.alternate && hexadecimal && magnitude != 0);

    std::array<char, bodyCapacity> digits {};
    std::array<char, bodyCapacity> body {};

    FormatSpec field = spec;

    std::string_view prefix = sign;

    int base = 10;

    std::size_t zeros = 0;

    if (octal) {
        base = 8;
    }

    if (hexadecimal) {
        base = 16;
    }

    const auto [digitsEnd, error] = std::to_chars(digits.data(), digits.data() + digits.size(), magnitude, base);

    std::size_t digitCount = static_cast<std::size_t>(digitsEnd - digits.data());

    const std::size_t precision = static_cast<std::size_t>(std::max(spec.precision, 0));

    if (spec.precision == 0 && magnitude == 0) {
        digitCount = 0;
    }

    if (precision > digitCount) {
        zeros = std::min(precision - digitCount, bodyCapacity - digitCount);
    }

    if (octal && spec.alternate && zeros == 0 && (digitCount == 0 || digits[0] != '0')) {
        zeros = 1;
    }

    char* const digitsStart = body.data() + zeros;
    char* const bodyEnd     = body.data() + body.size();

    const std::string_view text(body.data(), zeros + digitCount);

    std::fill_n(body.begin(), zeros, '0');

    std::copy_n(digits.begin(), digitCount, digitsStart);

    if (upper) {
        raiseCase(body.data(), bodyEnd);
    }

    if (hexPrefix && upper) {
        prefix = "0X";
    }
    else if (hexPrefix) {
        prefix = "0x";
    }

    if (spec.precision >= 0) {
        field.zeroPad = false;
    }

    putField(output, field, prefix, text);
}

static std::chars_format floatStyle(char conversion)
{
    std::chars_format style = std::chars_format::general;

    if (conversion == 'f') {
        style = std::chars_format::fixed;
    }

    if (conversion == 'e') {
        style = std::chars_format::scientific;
    }

    if (conversion == 'a') {
        style = std::chars_format::hex;
    }

    return style;
}

static std::to_chars_result writeMagnitude(double magnitude, std::span<char> body, std::chars_format style, int precision)
{
    char* const bodyEnd = body.data() + body.size();

    std::string_view word = "inf";

    if (std::isnan(magnitude)) {
        word = "nan";
    }

    if (! std::isfinite(magnitude)) {
        return { std::copy(word.begin(), word.end(), body.data()), std::errc() };
    }

    if (precision < 0) {
        return std::to_chars(body.data(), bodyEnd, magnitude, style);
    }

    return std::to_chars(body.data(), bodyEnd, magnitude, style, precision);
}

static void writeFloat(FormatOutput& output, const FormatSpec& spec, double value)
{
    constexpr int defaultPrecision = 6;

    const bool upper = spec.conversion >= 'A' && spec.conversion <= 'Z';

    char conversion = spec.conversion;

    if (upper) {
        conversion = static_cast<char>(conversion + ('a' - 'A'));
    }

    const bool hex = conversion == 'a';

    const std::chars_format style = floatStyle(conversion);

    std::array<char, 512> body {};
    std::array<char, 4>   prefix {};

    std::size_t prefixLength = 0;

    int precision = spec.precision;

    FormatSpec field = spec;

    if (std::signbit(value)) {
        prefix[prefixLength++] = '-';
    }
    else if (spec.plusSign) {
        prefix[prefixLength++] = '+';
    }
    else if (spec.spaceSign) {
        prefix[prefixLength++] = ' ';
    }

    if (hex) {
        prefix[prefixLength++] = '0';
        prefix[prefixLength++] = 'x';
    }

    if (precision < 0 && ! hex) {
        precision = defaultPrecision;
    }

    const double magnitude = std::fabs(value);

    const std::to_chars_result converted = writeMagnitude(magnitude, body, style, precision);

    if (! std::isfinite(magnitude)) {
        field.zeroPad = false;
    }

    const std::size_t bodyLength = static_cast<std::size_t>(converted.ptr - body.data());

    char* const bodyEnd   = body.data() + body.size();
    char* const prefixEnd = prefix.data() + prefix.size();

    if (upper) {
        raiseCase(body.data(), bodyEnd);
        raiseCase(prefix.data(), prefixEnd);
    }

    putField(output, field, std::string_view(prefix.data(), prefixLength), std::string_view(body.data(), bodyLength));
}

static void writeConversion(FormatOutput& output, const FormatSpec& spec, va_list* arguments)
{
    FormatSpec field = spec;

    switch (spec.conversion) {
        case 'd':
        case 'i': {
            const long long value = readSigned(spec, arguments);

            unsigned long long magnitude = static_cast<unsigned long long>(value);

            std::string_view sign;

            if (value < 0) {
                magnitude = 0ULL - magnitude;
                sign      = "-";
            }
            else if (spec.plusSign) {
                sign = "+";
            }
            else if (spec.spaceSign) {
                sign = " ";
            }

            writeInteger(output, spec, magnitude, sign);
            return;
        }

        case 'u':
        case 'o':
        case 'x':
        case 'X': {
            writeInteger(output, spec, readUnsigned(spec, arguments), {});
            return;
        }

        case 'p': {
            const std::uintptr_t address = reinterpret_cast<std::uintptr_t>(va_arg(*arguments, void*));

            writeInteger(output, spec, address, {});
            return;
        }

        case 'c': {
            const char character = static_cast<char>(va_arg(*arguments, int));

            putField(output, spec, {}, std::string_view(&character, 1));
            return;
        }

        case 's': {
            const char* text = va_arg(*arguments, const char*);

            std::size_t textLength = 0;
            std::size_t limit      = 0;

            if (text == nullptr) {
                text = "(null)";
            }

            if (spec.precision < 0) {
                textLength = std::strlen(text);
            }
            else {
                limit      = static_cast<std::size_t>(spec.precision);
                textLength = strnlen(text, limit);
            }

            field.zeroPad = false;

            putField(output, field, {}, std::string_view(text, textLength));
            return;
        }

        case 'f':
        case 'F':
        case 'e':
        case 'E':
        case 'g':
        case 'G':
        case 'a':
        case 'A': {
            double value = 0.0;

            if (spec.length == 'L') {
                value = static_cast<double>(va_arg(*arguments, long double));
            }
            else {
                value = va_arg(*arguments, double);
            }

            writeFloat(output, spec, value);
            return;
        }

        case '%': {
            putText(output, "%");
            return;
        }

        default:
            return;
    }
}

extern "C" int sequenceTreeFormat(char* buffer, std::size_t size, const char* format, va_list arguments)
{
    FormatOutput output { buffer, size, 0 };

    va_list remaining;

    va_copy(remaining, arguments);

    for (const char* cursor = format; *cursor != '\0'; ) {
        FormatSpec spec;

        if (*cursor != '%') {
            putText(output, std::string_view(cursor, 1));

            ++cursor;

            continue;
        }

        cursor = parseSpec(cursor + 1, spec, &remaining);

        writeConversion(output, spec, &remaining);
    }

    va_end(remaining);

    if (size > 0) {
        const std::size_t end = std::min(output.written, size - 1);

        buffer[end] = '\0';
    }

    return static_cast<int>(output.written);
}

extern "C" int sequenceTreePrint(char* buffer, std::size_t size, const char* format, ...)
{
    va_list arguments;

    int length = 0;

    va_start(arguments, format);

    length = sequenceTreeFormat(buffer, size, format, arguments);

    va_end(arguments);

    return length;
}

#if defined(__APPLE__)
extern "C" double sequenceTreeNumber(const char* text, char** end)
{
    return strtod_l(text, end, LC_C_LOCALE);
}
#else
#if defined(_WIN32)
static const std::unique_ptr<std::remove_pointer_t<_locale_t>, decltype(&_free_locale)> numberLocale(_create_locale(LC_NUMERIC, "C"), &_free_locale);
#else
static const std::unique_ptr<std::remove_pointer_t<locale_t>, decltype(&freelocale)> numberLocale(newlocale(LC_NUMERIC_MASK, "C", nullptr), &freelocale);
#endif

extern "C" double sequenceTreeNumber(const char* text, char** end)
{
    if (!numberLocale) {
        if (end != nullptr) {
            *end = const_cast<char*>(text);
        }

        return 0.0;
    }

#if defined(_WIN32)
    return _strtod_l(text, end, numberLocale.get());
#else
    return strtod_l(text, end, numberLocale.get());
#endif
}
#endif
