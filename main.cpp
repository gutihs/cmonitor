#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <ios>
#include <iostream>
#include <string>
#include <sys/proc_info.h>
#include <vector>
#include <ostream>
#include <libproc.h>
#include <mach/mach.h>

struct ProcessInfo {
  pid_t pid;
  std::string name;
  uint64_t rss_bytes;
};

std::string get_app_name(const std::string& path) {
  auto pos = path.find(".app/");
  if (pos == std::string::npos) {
    auto slash = path.find_last_of('/');
    return (slash != std::string::npos)
      ? path.substr(slash + 1)
      : path;
  }

  auto start = path.rfind('/', pos);
  if (start == std::string::npos)
    start = 0;
  else
    start += 1;

  return path.substr(start, pos - start + 4);
}

int main() {
  std::cout << "Initiating..." << std::endl;
  
  int bytes = proc_listpids(PROC_ALL_PIDS, 0, nullptr, 0);
  if (bytes <= 0) {
    perror("proc_listpids");
    return 1;
  }

  std::vector<pid_t> pids(bytes / sizeof(pid_t)); 

  bytes = proc_listpids(PROC_ALL_PIDS, 0, pids.data(), bytes);
  if (bytes <= 0) {
    perror("proc_listpids");
    return 1;
  }

  std::vector<ProcessInfo> processes;

  for (pid_t pid : pids) {
    if (pid == 0)
      continue;

    char name[PROC_PIDPATHINFO_MAXSIZE] = {0};
    if (proc_name(pid, name, sizeof(name)) <= 0)
      continue;
    
    proc_taskinfo taskinfo;
    int ret = proc_pidinfo(pid, 
                           PROC_PIDTASKINFO, 
                           0, 
                           &taskinfo, 
                           sizeof(taskinfo));
    if (ret != sizeof(taskinfo))
      continue;

    processes.push_back({
      pid,
      name,
      taskinfo.pti_resident_size
    });
  }

  std::sort(processes.begin(), processes.end(),
            [](const ProcessInfo& a, const ProcessInfo& b) {
              return a.rss_bytes > b.rss_bytes;
            });

  std::cout << std::left 
            << std::setw(8) << "PID"
            << std::setw(25) << "NAME"
            << std::setw(10) << "MEMORY(MB)"
            << std::endl;
  
  // min because could be less than 20
  size_t limit = std::min<size_t>(20, processes.size());

  for (size_t i = 0; i < limit; ++i) {
    const auto& p = processes[i]; 
    auto rss_mb = p.rss_bytes / (1024.0 * 1024.0);

    std::cout << std::left 
      << std::setw(8) << p.pid
      << std::setw(25) << p.name
      << std::setw(10) << std::fixed << std::setprecision(2) << rss_mb
      << std::endl;           
  }

  return 0;
}
