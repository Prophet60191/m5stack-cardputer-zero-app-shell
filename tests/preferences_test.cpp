// SPDX-License-Identifier: MIT
#include "application_config.h"
#include <filesystem>
#include <fstream>
#include <cstdlib>
#include <chrono>
#include <csignal>
#ifndef _WIN32
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#endif
std::string read(const std::filesystem::path& path) {
    std::ifstream file(path,std::ios::binary);
    return {std::istreambuf_iterator<char>(file),{}};
}
void expect(bool ok) { if (!ok) std::abort(); }
int main() {
    const auto root = std::filesystem::temp_directory_path() /
        ("cp0-preferences-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    expect(std::filesystem::create_directory(root));
    const auto blocker = root / "blocked";
    { std::ofstream file(blocker); file << "unrelated"; }
    app::DarkModePersistence state((blocker / "preferences.conf").string(), false);
    std::string error;
    expect(!state.pending() && state.flush(error));
    state.request(true);
    expect(!state.flush(error) && !error.empty() && state.pending());
    expect(!state.flush(error) && state.pending());
    // User can cancel a failed requested change without writing.
    state.request(false);
    expect(!state.pending() && state.flush(error));
    state.request(true);
    std::filesystem::remove(blocker);
    expect(state.flush(error) && !state.pending());
    app::ApplicationConfig config;
    expect(app::load_application_config((blocker / "preferences.conf").string(), config, error));
    expect(config.dark_mode);
    // If an unchanged value tries to rewrite, replacing the parent with a file fails.
    std::filesystem::remove_all(blocker);
    { std::ofstream file(blocker); file << "still unrelated"; }
    expect(state.flush(error) && !state.pending());
    state.request(false);
    expect(!state.flush(error) && state.pending());
    std::filesystem::remove(blocker);
    expect(state.flush(error));
    expect(app::load_application_config((blocker / "preferences.conf").string(), config, error));
    expect(!config.dark_mode);
    // A failed candidate write must leave the last good file intact, including
    // unrelated fields. File-size fault injection is confined to a child.
    const auto file=root/"atomic.conf";
    const std::string original="# Preserve comments\n[application]\ndark_mode=no\ncustom=value\n[other]\nsetting=retained\n";
    {std::ofstream output(file);output<<original;}
#ifndef _WIN32
    auto child=fork();expect(child>=0);
    if(child==0){
        signal(SIGXFSZ,SIG_IGN);rlimit limit{16,16};if(setrlimit(RLIMIT_FSIZE,&limit))_exit(2);
        app::DarkModePersistence pending(file.string(),false);pending.request(true);
        const bool failed=!pending.flush(error) && pending.pending() && !error.empty();
        _exit(failed && read(file)==original ? 0 : 1);
    }
    int status=0;expect(waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==0);
    expect(read(file)==original);
#endif
    app::DarkModePersistence pending(file.string(),false);pending.request(true);
    expect(pending.flush(error) && !pending.pending());
    auto expected=original;expected.replace(expected.find("dark_mode=no"),12,"dark_mode=yes");
    expect(read(file)==expected);
#ifndef _WIN32
    struct stat info{};expect(stat(file.c_str(),&info)==0 && (info.st_mode&0777)==0600);
#endif
    for(const auto& entry:std::filesystem::directory_iterator(root))
        expect(entry.path().filename().string().find(".tmp.")==std::string::npos);
    const auto cwd=std::filesystem::current_path();std::filesystem::current_path(root);
    expect(app::save_application_config("relative.conf",config,error));
    std::filesystem::current_path(cwd);
#ifndef _WIN32
    const auto link=root/"linked.conf";
    std::filesystem::create_symlink(file,link);
    const auto preserved=read(file);
    expect(!app::save_application_config(link.string(),config,error) && read(file)==preserved);
    expect(!app::save_application_config(root.string(),config,error));
    const auto fifo=root/"input.fifo";expect(mkfifo(fifo.c_str(),0600)==0);
    expect(!app::save_application_config(fifo.string(),config,error));
#endif
    const auto oversized=root/"huge.conf";
    {std::ofstream output(oversized);output<<std::string(1048577,'x');}
    expect(!app::save_application_config(oversized.string(),config,error));
    expect(std::filesystem::file_size(oversized)==1048577);
    std::filesystem::remove_all(root);
}
