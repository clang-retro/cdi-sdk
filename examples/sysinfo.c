// Shows information from OS-9 system calls: the process ID, the user, the
// date and time, the program module header and the standard paths.
#include <os9.h>
#include <os9calls.h>
#include <stdio.h>

// Prints the device type and the device name of a standard path.
static void show_path(unsigned short path) {
  unsigned char opt[128];
  char name[32];
  int err = os9_gs_opt(path, opt);
  if (err) {
    printf("path %u: error %d\n", path, err);
    return;
  }
  if (os9_gs_devnm(path, name))
    name[0] = 0;
  printf("path %u: device type %u%s%s\n", path, opt[0], name[0] ? ", /" : "",
         name);
}

// Prints the information, then "sysinfo done".
int main(void) {
  unsigned short pid, priority;
  unsigned long user;
  if (!os9_id(&pid, &user, &priority))
    printf("process %u, priority %u, user %lu.%lu\n", pid, priority,
           user >> 16, user & 0xffff);

  unsigned long t, d;
  unsigned short day;
  unsigned long ticks;
  if (!os9_time(OS9_TIME_GREGORIAN_TICKS, &t, &d, &day, &ticks))
    printf("date %04lu-%02lu-%02lu %02lu:%02lu:%02lu, day %u, %lu ticks/s\n",
           d >> 16, (d >> 8) & 0xff, d & 0xff, t >> 16, (t >> 8) & 0xff,
           t & 0xff, day, ticks >> 16);

  const struct os9_modhdr *m = os9_module();
  printf("module %s: size %lu, edition %u, data %lu, stack %lu\n",
         os9_modname(m), m->m_size, m->m_edit, m->m_mem, m->m_stack);

  for (unsigned short p = 0; p < 3; ++p)
    show_path(p);
  printf("sysinfo done\n");
  return 0;
}
