/* CUT-UP - a small web page with the cutting sheets, for a laptop, iPad or phone on the same Wi-Fi. From FOSSIL.
 * It only gives: nothing can be sent to the Brick, and only pictures in the CUT folder can be seen. It's there only while the
 * CUT OUT screen is open, and only for who has the address with its five letters. */
#ifndef CUTUP_SEND_H
#define CUTUP_SEND_H
int  send_start(void);                  /* 0: it can't */
void send_stop(void);                   /* cuts off what's still on its way */
void send_show(const char *file);       /* this one comes first on the page */
const char *send_url(double now);       /* "" while there's no Wi-Fi; looks again every 2 s */
int  send_count(void);                  /* sheets collected since the start */
#endif
