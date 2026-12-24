#pragma once

// The files of a game that runs where it can read none (msg::Files), read for it.

#include <zengine/messages.hpp>

#include <filesystem>
#include <string>

namespace zen {

/// What is in the assets folder, by the names a game asks for them ("ships/one.png"). Of a picture only its
/// beginning is taken, which says how big it is, and a sound is left out: whoever draws and plays them reads
/// them. No more than `most` bytes in all; `left_out` says in words what was too much, or nothing. `real` is the
/// folder as std::filesystem::canonical has it, and what has taken its place by then is not read (detail::bytes_in).
msg::Files files_of(const std::filesystem::path& real, std::size_t most, std::string* left_out);

} // namespace zen
