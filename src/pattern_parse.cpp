#include "interface.hpp"

static bool IsSpace(char c) noexcept
{
    return c == ' ' || c == '\f' || c == '\n' || c == '\r' || c == '\t' || c == '\v';
}

// returns (val, mask) or std::nullopt if this is not a valid value
static std::optional<std::pair<uint8_t, uint8_t>> HexToByte(char c1, char c2)
{
    uint8_t val = 0;
    uint8_t mask = 0;
    for (int i = 0; i < 2; i++) {
        char c = i == 0 ? c1 : c2;
        if (c == '?' || c == '*' || c == '_')
            continue;
        uint8_t valPart;
        if (c >= '0' && c <= '9')
            valPart = c - '0';
        else if (c >= 'a' && c <= 'f')
            valPart = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F')
            valPart = c - 'A' + 10;
        else
            return std::nullopt;
        // this allows for patterns like "AA B? CC", but we don't test for that in this library
        val |= valPart << ((1 - i) * 4);
        mask |= 0xF << ((1 - i) * 4);
    }
    return std::make_pair(val, mask);
}

std::optional<Pattern> Pattern::FromString(std::string_view sv)
{
    Pattern p;
    size_t i = 0;

    while (i < sv.size()) {
        // skip whitespace
        while (i < sv.size() && IsSpace(sv[i]))
            i++;

        // should have at least two characters left
        if (i + 1 == sv.size())
            return std::nullopt;

        // we should be able to parse the next two consecutive characters as a valid byte
        auto nextByte = HexToByte(sv[i], sv[i + 1]);
        if (!nextByte.has_value())
            return std::nullopt;

        auto [b, m] = *nextByte;
        p.bytes.push_back(b);
        p.mask.push_back(m);
        p.size++;
        i += 2;
    }

    return p;
}
