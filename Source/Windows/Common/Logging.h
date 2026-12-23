// SPDX-License-Identifier: MIT
#pragma once

namespace FEX::Windows::Logging {
void Init();
// Bounded diagnostic line that is written through __wine_dbg_output even when FEX logging is silent.
void ForceLog(const char* Message);
} // namespace FEX::Windows::Logging
