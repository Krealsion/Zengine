#include "workshop.hpp"

#include <zengine/assets.hpp>
#include <zengine/kept.hpp>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>

namespace zen {

namespace fs = std::filesystem;

std::optional<Recipe> Recipe::beside(const fs::path& program) {
  fs::path file = program;
  file.replace_extension(".zengine");
  std::ifstream in(file, std::ios::binary);
  if (!in) return std::nullopt;
  const auto kept = Kept::from_text(std::string(std::istreambuf_iterator<char>(in), {}));
  if (!kept) return std::nullopt;
  const auto word = [&](const char* name) {
    const Kept* k = kept->find(name);
    return k && k->as_text() ? *k->as_text() : std::string{};
  };
  const auto words = [&](const char* name) {
    std::vector<std::string> out;
    std::stringstream all(word(name));
    for (std::string each; std::getline(all, each, ';');)
      if (!each.empty()) out.push_back(each);
    return out;
  };
  Recipe r;
  r.name = word("name");
  r.cmake = word("cmake");
  r.build_folder = word("build");
  r.config = word("config");
  r.targets = words("targets");
  for (const std::string& s : words("sources")) r.sources.push_back(detail::path_of(s));
  r.assets = detail::path_of(word("assets"));
  r.weaves = words("weaves");
  return r;
}

Workshop::Workshop(Recipe recipe)
    : _recipe(std::move(recipe)), _sources(sources()), _assets(assets()) {}

Workshop::~Workshop() {
  if (_worker.joinable()) _worker.join();
}

Workshop::Stamps Workshop::sources() const {
  // The sources named, and the headers beside them, which nobody has to name.
  Stamps out;
  std::set<fs::path> folders;
  std::error_code bad;
  for (const fs::path& s : _recipe.sources) {
    if (const auto t = fs::last_write_time(s, bad); !bad) out[s] = t;
    folders.insert(s.parent_path());
  }
  for (const fs::path& folder : folders) {
    for (const auto& e : fs::directory_iterator(folder, bad)) {
      const auto kind = e.path().extension();
      if (kind != ".hpp" && kind != ".h" && kind != ".inl") continue;
      if (const auto t = fs::last_write_time(e.path(), bad); !bad) out[e.path()] = t;
    }
  }
  return out;
}

Workshop::Stamps Workshop::assets() const {
  Stamps out;
  std::error_code bad;
  if (_recipe.assets.empty()) return out;
  for (auto e = fs::recursive_directory_iterator(_recipe.assets, bad); !bad && e != fs::end(e); e.increment(bad)) {
    if (e->is_regular_file(bad)) out[e->path()] = e->last_write_time(bad);
  }
  return out;
}

void Workshop::look() {
  const auto now = std::chrono::steady_clock::now();
  if (now - _looked < std::chrono::milliseconds(250)) return;
  _looked = now;
  if (Stamps s = sources(); s != _sources) {
    _sources = std::move(s);
    _again = true;
  }
  if (_again && !_building) {
    _again = false;
    build();
  }
  if (Stamps a = assets(); a != _assets) {
    _assets = std::move(a);
    _assets_changed = true;
  }
}

std::optional<Workshop::Outcome> Workshop::finished() {
  const std::lock_guard hold(_lock);
  return std::exchange(_outcome, std::nullopt);
}

void Workshop::build() {
  if (_worker.joinable()) _worker.join();
  _building = true;
  _worker = std::thread([this] {
    const auto from = std::chrono::steady_clock::now();
    std::vector<std::string> words{_recipe.cmake, "--build", _recipe.build_folder};
    if (!_recipe.config.empty()) words.insert(words.end(), {"--config", _recipe.config});
    words.push_back("--target");
    words.insert(words.end(), _recipe.targets.begin(), _recipe.targets.end());
    std::vector<const char*> args;
    for (const std::string& w : words) args.push_back(w.c_str());
    args.push_back(nullptr);

    Outcome out;
    const SDL_PropertiesID how = SDL_CreateProperties();
    SDL_SetPointerProperty(how, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, args.data());
    SDL_SetNumberProperty(how, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetBooleanProperty(how, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    SDL_Process* process = SDL_CreateProcessWithProperties(how);
    SDL_DestroyProperties(how);
    if (!process) {
      out.errors.push_back("The build could not be started: " + std::string(SDL_GetError()));
    } else {
      std::size_t size = 0;
      int code = 1;
      void* said = SDL_ReadProcess(process, &size, &code);
      std::istringstream lines(std::string(static_cast<const char*>(said), said ? size : 0));
      SDL_free(said);
      SDL_DestroyProcess(process);
      out.ok = code == 0;
      std::string last;
      for (std::string line; std::getline(lines, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (!line.empty()) last = line;
        const bool wrong = line.find("error ") != std::string::npos || line.find("error:") != std::string::npos;
        if (!wrong || out.ok) continue;
        // MSBuild says which project at the end of every line, and says each thing twice.
        if (const auto project = line.rfind(" ["); project != std::string::npos && line.back() == ']') line.resize(project);
        line.erase(0, line.find_first_not_of(' '));
        if (std::find(out.errors.begin(), out.errors.end(), line) == out.errors.end()) out.errors.push_back(line);
      }
      if (!out.ok && out.errors.empty()) out.errors.push_back(last.empty() ? "The build failed and said nothing." : last);
    }
    out.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count();
    const std::lock_guard hold(_lock);
    _outcome = std::move(out);
    _building = false;
  });
}

} // namespace zen
