#include "platform/native/driver/src/internal.h"

#include <string.h>

#include "records/refusal.h"

void driver_apply(struct driver_state *driver, const uint8_t *bytes, uint32_t length) {
    if (driver->replaying && driver->engine.action_count > 0) {
        jui_engine_outbox_clear(&driver->engine);
    }
    JuiBytes record = {bytes, length};
    JuiApplyStatus status = driver_recorder.apply != NULL ? driver_recorder.apply(&driver->engine, record) : jui_engine_apply(&driver->engine, record);
    if (status != jui_apply_ok) {
        RecordsHeader header;
        memcpy(&header, bytes, sizeof header);
        driver->report.refused++;
        driver->report.refused_kind = header.kind;
        driver->report.refused_status = status;
        (void)records_refusal(&driver->errors, bytes, length, records_code_validation_failed);
    }
}
