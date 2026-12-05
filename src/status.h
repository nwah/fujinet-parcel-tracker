#ifndef STATUS_H
#define STATUS_H

/* English label for an event icon class ("icon delivered" or "delivered").
   Returns 0 if the slug is unknown or "other". */
const char *status_label(const char *cls);

#endif
