/* SPDX-License-Identifier: BSD-3-Clause */

#ifndef MRUBYC_CONSOLE_H
#define MRUBYC_CONSOLE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*mrubyc_console_sink_fn)(void *user, int fd, const void *bytes, size_t length);

void mrubyc_console_set_sink(mrubyc_console_sink_fn sink, void *user);

#ifdef __cplusplus
}
#endif

#endif
