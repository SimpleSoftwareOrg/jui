#include <stdint.h>
#include <stdio.h>

enum { words_per_line = 13, word_bytes = 4 };

static int write_word(FILE *output, uint32_t word, unsigned *column) {
    if (*column == 0 && fprintf(output, "   ") < 0) return 1;
    if (fprintf(output, " 0x%08x,", word) < 0) return 1;
    *column = (*column + 1) % words_per_line;
    if (*column == 0 && fprintf(output, "\n") < 0) return 1;
    return 0;
}

static int write_header(FILE *input, FILE *output) {
    uint8_t bytes[word_bytes];
    uint32_t word;
    unsigned column = 0;
    size_t got;
    if (fprintf(output, "static const uint32_t quad_spirv[] = {\n") < 0) return 1;
    for (;;) {
        got = fread(bytes, 1, sizeof bytes, input);
        if (got == 0) break;
        if (got != sizeof bytes) return 1;
        word = (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) | ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
        if (write_word(output, word, &column) != 0) return 1;
    }
    if (ferror(input)) return 1;
    if (column != 0 && fprintf(output, "\n") < 0) return 1;
    if (fprintf(output, "};\n") < 0) return 1;
    return ferror(output) ? 1 : 0;
}

int main(int argc, char **argv) {
    FILE *input;
    FILE *output;
    int status;
    if (argc != 3) return 2;
    input = fopen(argv[1], "rb");
    output = fopen(argv[2], "wb");
    if (input == NULL || output == NULL) return 1;
    status = write_header(input, output);
    if (fclose(input) != 0) status = 1;
    if (fclose(output) != 0) status = 1;
    return status;
}
