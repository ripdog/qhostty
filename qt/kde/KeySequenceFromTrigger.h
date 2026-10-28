#pragma once

#include <QKeySequence>

#include <ghostty.h>

// Converts a trigger reported by `ghostty_config_trigger` into the key
// sequence Qt would show for it. Returns an empty sequence for an action that
// has no binding, and for triggers Qt has no name for.
[[nodiscard]] QKeySequence keySequenceFromTrigger(
    const ghostty_input_trigger_s& trigger);
