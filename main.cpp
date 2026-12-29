#include "http_server.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#ifdef _WIN32
  #include <windows.h>
  #include <shellapi.h>
#endif

namespace fs = std::filesystem;

static std::string findGameHtmlPath(const char* argv0) {
  std::vector<fs::path> candidates;
  if (argv0 && *argv0) {
    fs::path exeDir = fs::absolute(fs::path(argv0)).parent_path();
    candidates.push_back(exeDir / "assets" / "index.html");
    candidates.push_back(exeDir / "index.html");
    candidates.push_back(exeDir.parent_path() / "assets" / "index.html");
    candidates.push_back(exeDir.parent_path() / "index.html");
  }
  candidates.push_back(fs::current_path() / "assets" / "index.html");
  candidates.push_back(fs::current_path() / "index.html");

  for (const auto& p : candidates) {
    std::error_code ec;
    if (fs::exists(p, ec) && fs::is_regular_file(p, ec)) {
      return p.string();
    }
  }
  return {};
}

static void launchDesktopGameWindow(const std::string& url) {
#ifdef _WIN32
  // Launch clean standalone desktop app window via Edge WebView/App mode (preinstalled on Windows 10/11)
  std::string args = "--app=" + url + " --window-size=1280,720";
  HINSTANCE res = ShellExecuteA(nullptr, "open", "msedge.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
  if (reinterpret_cast<intptr_t>(res) <= 32) {
    ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
  }
#elif defined(__APPLE__)
  std::string cmd = "open \"" + url + "\"";
  std::system(cmd.c_str());
#else
  // Prefer frameless app window in Chromium/Chrome, fall back to xdg-open
  std::string cmd =
      "(chromium --app=\"" + url + "\" --window-size=1280,720 >/dev/null 2>&1 || "
      "google-chrome --app=\"" + url + "\" --window-size=1280,720 >/dev/null 2>&1 || "
      "xdg-open \"" + url + "\" >/dev/null 2>&1) &";
  std::system(cmd.c_str());
#endif
}

int main(int argc, char** argv) {
  std::cout << "==============================================\n";
  std::cout << "  RUNNING FOR LIFE - C++17 Desktop Runtime\n";
  std::cout << "==============================================\n";

  const std::string htmlPath = findGameHtmlPath(argc > 0 ? argv[0] : nullptr);
  if (htmlPath.empty()) {
    std::cerr << "[Error] Could not find assets/index.html next to executable.\n";
    return 1;
  }

  std::ifstream ifs(htmlPath, std::ios::binary);
  if (!ifs) {
    std::cerr << "[Error] Failed to read " << htmlPath << "\n";
    return 1;
  }
  std::ostringstream ss;
  ss << ifs.rdbuf();
  std::string html = ss.str();

  rfl::LocalAssetServer server(std::move(html));
  if (!server.start()) {
    std::cerr << "[Error] Failed to start local loopback game server.\n";
    return 1;
  }

  std::cout << "[OK] Loaded game engine bundle (" << htmlPath << ")\n";
  std::cout << "[OK] Serving at: " << server.url() << "\n";
  std::cout << "[OK] Launching game window... Press ENTER in this terminal to quit.\n";

  launchDesktopGameWindow(server.url());

  std::string dummy;
  std::getline(std::cin, dummy);
  server.stop();
  return 0;
}
