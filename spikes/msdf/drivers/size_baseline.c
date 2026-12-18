int jui_text_run(const unsigned char *input, int first, int second, unsigned char *output)
{
    output[0] = (unsigned char)(input[first] + second);
    return output[1];
}
