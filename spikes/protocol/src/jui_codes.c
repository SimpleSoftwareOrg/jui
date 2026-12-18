#include "jui_codes.h"

static const char *const code_names[JUI_CODE_COUNT] = {
    "OK",
    "VALIDATION_FAILED",
    "UNALLOWED_PARENT",
    "UNALLOWED_CHILD",
    "INTEGRITY_ERROR",
    "CATALOG_NOT_FOUND",
    "CATALOG_ERROR",
    "EXPRESSION_ERROR",
    "EXECUTION_ERROR",
    "INVALID_FUNCTION_CALL",
    "UNKNOWN_FUNCTION",
    "RECURSION_LIMIT_EXCEEDED",
    "DATA_ERROR",
    "INVALID_ACTION",
    "INVALID_RESERVED_KEY",
};

const char *jui_code_name(enum jui_code code)
{
    if ((unsigned)code >= JUI_CODE_COUNT) {
        return "UNKNOWN";
    }
    return code_names[code];
}
