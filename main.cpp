#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <ios>
#include <iostream>
#include <string>
#include <sys/_types/_pid_t.h>
#include <sys/proc_info.h>
#include <unordered_map>
#include <vector>
#include <ostream>
#include <libproc.h>
#include <mach/mach.h>

struct AppInfo {
  std::string name;
  uint64_t rss_bytes = 0;
  size_t process_count = 0;
};

std::string get_app_name(const std::string& path) {
    size_t pos = path.size();

    while (true) {
        pos = path.rfind('/', pos);
        if (pos == std::string::npos)
            break;

        if (pos >= 4 && path.compare(pos - 4, 4, ".app") == 0) {
            // Retroceder hasta el inicio del bundle
            size_t start = path.rfind('/', pos - 4);
            if (start == std::string::npos)
                start = 0;
            else
                start += 1;

            return path.substr(start, pos - start);
        }

        if (pos == 0)
            break;
        pos--;
    }

    // Fallback: nombre del binario
    size_t slash = path.find_last_of('/');
    return (slash != std::string::npos)
        ? path.substr(slash + 1)
        : path;
}

void get_apps_info(std::unordered_map<std::string, AppInfo> &apps, std::vector<pid_t> pids) {
  for (pid_t pid : pids) {
    if (pid == 0)
      continue;

    char path_name[PROC_PIDPATHINFO_MAXSIZE] = {0};
    if (proc_name(pid, path_name, sizeof(path_name)) <= 0)
      continue;
    
    proc_taskinfo taskinfo;
    int ret = proc_pidinfo(pid, 
                           PROC_PIDTASKINFO, 
                           0, 
                           &taskinfo, 
                           sizeof(taskinfo));
    if (ret != sizeof(taskinfo))
      continue;

    std::string app_name = get_app_name(path_name);

    auto& app = apps[app_name];
    app.name = app_name;
    app.rss_bytes += taskinfo.pti_resident_size;
    app.process_count += 1;
  }
}

void show_table(std::unordered_map<std::string, AppInfo> &apps) {
  std::vector<AppInfo> app_list;
  app_list.reserve(apps.size());

  for (auto& [_, app] : apps) {
    app_list.push_back(app);
  }

  std::sort(app_list.begin(), app_list.end(),
            [](const AppInfo& a,const AppInfo& b) {
              return a.rss_bytes > b.rss_bytes;
            });

  std::cout << std::left 
            << std::setw(40) << "APP"
            << std::setw(20) << "MEMORY RSS(MB)"
            << std::setw(10) << "PROCS"
            << std::endl;
  
  // min because could be less than 20
  size_t limit = std::min<size_t>(20, app_list.size());

  for (size_t i = 0; i < limit; ++i) {
    const auto& a = app_list[i]; 
    auto rss_mb = a.rss_bytes / (1024.0 * 1024.0);

    std::cout << std::left 
      << std::setw(40) << a.name
      << std::setw(20) << std::fixed << std::setprecision(2) << rss_mb
      << std::setw(10) << a.process_count
      << std::endl;           
  }
}

int main() {
  std::cout << "Initiating..." << std::endl;
  
  int bytes = proc_listpids(PROC_ALL_PIDS, 0, nullptr, 0);
  if (bytes <= 0) {
    std::cout << "Error: cannot obtain PIDs bytes" << std::endl;
    return 1;
  }

  std::vector<pid_t> pids(bytes / sizeof(pid_t)); 
  bytes = proc_listpids(PROC_ALL_PIDS, 0, pids.data(), bytes);
  if (bytes <= 0) {
    std::cout << "Error: cannot obtain PID list" << std::endl;
    return 1;
  }

  std::unordered_map<std::string, AppInfo> apps;
  get_apps_info(apps, pids);

  show_table(apps);

  return 0;
}
