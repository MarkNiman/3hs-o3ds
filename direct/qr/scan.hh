// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

namespace direct {
// Requires gfxInitDefault() with only the top screen used for console output.
// Scans a single printable HTTPS URL. On cancellation, failure or timeout
// returns false and leaves out empty. Callers must validate the destination
// and ask for confirmation before making any network request.
bool scan_url(std::string& out);
}
