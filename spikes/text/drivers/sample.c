#include "sample.h"

const char jui_sample_text[] =
    "Hamburgefonstiv 0123456789 AVATAR Ty. "
    "Жълтата дюля беше щастлива, че пухът, който цъфна, замръзна като гьон. "
    "Ξεσκεπάζω την ψυχοφθόρα βδελυγμία.";
const int jui_sample_length = (int)sizeof(jui_sample_text) - 1;

static int continuation_bits(const char *text, int index)
{
    return (int)((unsigned char)text[index] & 0x3Fu);
}

static int sequence_length(unsigned char lead)
{
    if (lead < 0x80u) {
        return 1;
    }
    if (lead < 0xE0u) {
        return 2;
    }
    if (lead < 0xF0u) {
        return 3;
    }
    return 4;
}

int jui_utf8_decode(const char *text, int length, int offset, unsigned *codepoint)
{
    unsigned char lead = (unsigned char)text[offset];
    int count = sequence_length(lead);
    unsigned value;
    int index;
    if (offset + count > length) {
        *codepoint = 0xFFFDu;
        return length - offset;
    }
    value = count == 1 ? lead : (unsigned)(lead & (0xFFu >> (count + 1)));
    for (index = 1; index < count; index += 1) {
        value = (value << 6) | (unsigned)continuation_bits(text, offset + index);
    }
    *codepoint = value;
    return count;
}
