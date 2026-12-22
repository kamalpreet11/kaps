/* kaps-notify: posts a Darwin notification on the iPod, so scripts run over
 * SSH can talk to Kaps. Usage: kaps-notify dev.kaps.screenshot
 * With a number, the number rides along as the notification's state:
 * kaps-notify dev.kaps.city 21260 */
#include <notify.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
  if (argc != 2 && argc != 3) {
    fprintf(stderr, "usage: kaps-notify <notification name> [number]\n");
    return 2;
  }
  if (argc == 3) {
    int token;
    if (notify_register_check(argv[1], &token) != NOTIFY_STATUS_OK) return 1;
    if (notify_set_state(token, (uint64_t)strtoull(argv[2], NULL, 10)) != NOTIFY_STATUS_OK) return 1;
  }
  return notify_post(argv[1]) == NOTIFY_STATUS_OK ? 0 : 1;
}
