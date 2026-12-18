/* kaps-notify: posts a Darwin notification on the iPod, so scripts run over
 * SSH can talk to Kaps. Usage: kaps-notify dev.kaps.screenshot */
#include <notify.h>
#include <stdio.h>

int main(int argc, char *argv[]) {
  if (argc != 2) {
    fprintf(stderr, "usage: kaps-notify <notification name>\n");
    return 2;
  }
  return notify_post(argv[1]) == NOTIFY_STATUS_OK ? 0 : 1;
}
