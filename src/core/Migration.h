#pragma once
#include "BankLibrary.h"
#include "ShaperBoxLibrary.h"

namespace shapershell
{
    // One-time move of the "Banks@X" packs added to ShaperBox's own library into ShaperShell
    // banks: one bank per pack, presets in pack order, names without the trailing " [X]".
    // Writes <library root>/.migrated and does nothing if it exists. Returns presets migrated.
    int migrateBanksPacks (const SbIndex&, BankLibrary&);
}
