#pragma once

// The one place where the engine reads a file.

#include <filesystem>
#include <optional>
#include <string>

namespace zen::detail {

/// Whether this is built as a WebAssembly module, for Loom's box: there is no file in there, no folder and
/// no font of the machine's, and nothing of the engine may so much as ask for one, as the box opens no module
/// that does.
#if defined(__wasm__)
inline constexpr bool boxed = true;
#else
inline constexpr bool boxed = false;
#endif

/// The file's bytes, or nothing when there is no such file.
std::optional<std::string> file_bytes(const std::filesystem::path& path);

} // namespace zen::detail
