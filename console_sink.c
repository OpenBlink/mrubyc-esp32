/* SPDX-License-Identifier: BSD-3-Clause */

#include "hal.h"
#include "mrubyc_console.h"

static portMUX_TYPE sink_lock = portMUX_INITIALIZER_UNLOCKED;
static mrubyc_console_sink_fn console_sink;
static void *console_user;

void mrubyc_console_set_sink(mrubyc_console_sink_fn sink, void *user)
{
  portENTER_CRITICAL(&sink_lock);
  console_sink = sink;
  console_user = user;
  portEXIT_CRITICAL(&sink_lock);
}

bool mrubyc_console_try_write(int fd, const void *bytes, size_t length)
{
  portENTER_CRITICAL(&sink_lock);
  mrubyc_console_sink_fn sink = console_sink;
  void *user = console_user;
  portEXIT_CRITICAL(&sink_lock);
  if (sink == NULL) {
    return false;
  }

  sink(user, fd, bytes, length);
  return true;
}
