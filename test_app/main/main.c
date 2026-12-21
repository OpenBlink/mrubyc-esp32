#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sdkconfig.h"
#include "mrubyc.h"
#include "hello_bytecode.h"

_Static_assert(MRBC_EXCEPTION_CALL_NEST_LEVEL == CONFIG_MRUBYC_EXCEPTION_CALL_NEST_LEVEL,
               "exception backtrace capacity mismatch");
_Static_assert(sizeof(((mrbc_exception *)0)->call_nest) / sizeof(mrbc_sym) ==
               CONFIG_MRUBYC_EXCEPTION_CALL_NEST_LEVEL, "exception layout mismatch");
_Static_assert(sizeof(((mrbc_tcb *)0)->name) == CONFIG_MRUBYC_TASK_NAME_LEN + 1,
               "task name layout mismatch");
_Static_assert(sizeof(((mrbc_string *)0)->size) * 8 == CONFIG_MRUBYC_STRING_SIZE_BITS,
               "string length layout mismatch");
#if defined(CONFIG_MRUBYC_ALLOC_PROFILING) != defined(MRBC_USE_ALLOC_PROF)
#error "Allocator profiling mode mismatch"
#endif
#if defined(CONFIG_MRUBYC_DISABLE_LEGACY_VALUE_MACROS) == defined(GET_TT_ARG)
#error "Legacy value macro mode mismatch"
#endif
#if defined(MRBC_OUT_OF_MEMORY) || defined(MRBC_ABORT_BY_EXCEPTION)
#error "Private fatal hooks leaked to consumer"
#endif
#if defined(CONFIG_MRUBYC_ALLOC_LIBC) && (defined(CONFIG_MRUBYC_OOM_POOL_STATS) || defined(CONFIG_MRUBYC_ALLOC_PROFILING))
#error "Pool-only options enabled under libc allocation"
#endif
#if defined(MRBC_ALLOC_FLI_BIT_WIDTH) || defined(MRBC_ALLOC_SLI_BIT_WIDTH) || \
    defined(MRBC_ALLOC_IGNORE_LSBS) || defined(MRBC_MIN_MEMORY_BLOCK_SIZE)
#error "Private pool allocator tunables leaked to consumer"
#endif
#if defined(CONFIG_MRUBYC_FLOAT_NONE) != (MRBC_USE_FLOAT == 0) || \
    defined(CONFIG_MRUBYC_USE_STRING) != MRBC_USE_STRING || \
    defined(CONFIG_MRUBYC_INT16) != defined(MRBC_INT16) || \
    defined(CONFIG_MRUBYC_ALLOC_VMID) != defined(MRBC_ALLOC_VMID) || \
    defined(CONFIG_MRUBYC_ALLOC_16BIT) != defined(MRBC_ALLOC_16BIT) || \
    defined(CONFIG_MRUBYC_ALLOC_24BIT) != defined(MRBC_ALLOC_24BIT) || \
    defined(CONFIG_MRUBYC_BIG_ENDIAN) != defined(MRBC_BIG_ENDIAN) || \
    defined(CONFIG_MRUBYC_LITTLE_ENDIAN) != defined(MRBC_LITTLE_ENDIAN) || \
    defined(CONFIG_MRUBYC_REQUIRE_32BIT_ALIGNMENT) != defined(MRBC_REQUIRE_32BIT_ALIGNMENT) || \
    defined(CONFIG_MRUBYC_REQUIRE_64BIT_ALIGNMENT) != defined(MRBC_REQUIRE_64BIT_ALIGNMENT)
#error "Read-only Kconfig values do not match the upstream configuration"
#endif

_Static_assert(MAX_VM_COUNT == CONFIG_MRUBYC_MAX_VM_COUNT, "VM count mismatch");
_Static_assert(MAX_REGS_SIZE == CONFIG_MRUBYC_MAX_REGS_SIZE, "register count mismatch");
_Static_assert(MAX_SYMBOLS_COUNT == CONFIG_MRUBYC_MAX_SYMBOLS_COUNT, "symbol count mismatch");
_Static_assert(MRBC_USE_FLOAT == CONFIG_MRUBYC_FLOAT_VALUE, "float mode mismatch");
_Static_assert(MRBC_TICK_UNIT == CONFIG_MRUBYC_TICK_VALUE, "tick period mismatch");
_Static_assert(MRBC_TIMESLICE_TICK_COUNT == CONFIG_MRUBYC_TIMESLICE_TICK_COUNT, "time slice mismatch");
#if defined(CONFIG_MRUBYC_USE_MATH) != MRBC_USE_MATH
#error "Math mode mismatch"
#endif
#if defined(CONFIG_MRUBYC_USE_STRING_UTF8) != MRBC_USE_STRING_UTF8
#error "UTF-8 mode mismatch"
#endif
#if defined(CONFIG_MRUBYC_USE_UNICODE_CASE) != MRBC_USE_UNICODE_CASE
#error "Unicode casing mode mismatch"
#endif
#if defined(CONFIG_MRUBYC_SCHEDULER_EXIT) != MRBC_SCHEDULER_EXIT
#error "Scheduler exit mode mismatch"
#endif
#if defined(CONFIG_MRUBYC_DEBUG) != defined(MRBC_DEBUG)
#error "Debug layout mismatch"
#endif
#if defined(CONFIG_MRUBYC_INT64) != defined(MRBC_INT64)
#error "Integer width mismatch"
#endif
#if defined(CONFIG_MRUBYC_NAN_BOXING) != defined(MRBC_NAN_BOXING)
#error "NaN boxing mode mismatch"
#endif
#if defined(CONFIG_MRUBYC_NAN_BOXING) && !defined(CONFIG_MRUBYC_DISABLE_LEGACY_VALUE_MACROS)
#error "NaN boxing must disable legacy value macros"
#endif
#if defined(CONFIG_MRUBYC_SUPPORT_OP_EXT) != defined(MRBC_SUPPORT_OP_EXT)
#error "Extended opcode mode mismatch"
#endif
#if defined(CONFIG_MRUBYC_INSTANCE_DESTRUCTOR) != MRBC_INSTANCE_DESTRUCTOR
#error "Instance destructor mode mismatch"
#endif
#if defined(CONFIG_MRUBYC_ALLOC_LIBC) != defined(MRBC_ALLOC_LIBC)
#error "Allocator mode mismatch"
#endif
#if defined(CONFIG_MRUBYC_NO_TIMER) != defined(MRBC_NO_TIMER)
#error "Timer mode mismatch"
#endif
#if defined(CONFIG_MRUBYC_CONVERT_CRLF) != defined(MRBC_CONVERT_CRLF)
#error "Console mode mismatch"
#endif

#if defined(CONFIG_MRUBYC_TEST_PARITY) && CONFIG_MRUBYC_STRING_SIZE_BITS == 32
static _Alignas(8) uint8_t pool[96 * 1024];
#else
static _Alignas(8) uint8_t pool[32 * 1024];
#endif

#if defined(CONFIG_MRUBYC_TEST_PARITY)
#include "parity_bytecode.h"
#include "rite0300_hello.h"
#endif
#if defined(CONFIG_MRUBYC_TEST_PARITY) || defined(CONFIG_MRUBYC_TEST_EXCEPTION)
#include "unhandled_bytecode.h"
#endif

#if defined(CONFIG_MRUBYC_TEST_PARITY) || !MRBC_INSTANCE_DESTRUCTOR
#if MRBC_INSTANCE_DESTRUCTOR
static unsigned int destructor_calls;

static void count_destructor(mrbc_value *instance)
{
  if (mrbc_type(*instance) != MRBC_TT_OBJECT) abort();
  ++destructor_calls;
}
#endif

static void check_instance_release(void)
{
  mrbc_class *cls = mrbc_define_class(NULL, "ReleaseProbe", NULL);
  if (!cls) abort();
#if MRBC_INSTANCE_DESTRUCTOR
  mrbc_define_destructor(cls, count_destructor);
#endif

#ifndef MRBC_ALLOC_LIBC
  struct MRBC_ALLOC_STATISTICS before, after;
  mrbc_alloc_statistics(&before);
#endif
  mrbc_value instance = mrbc_instance_new(NULL, cls, 0);
  if (mrbc_type(instance) != MRBC_TT_OBJECT) abort();
  mrbc_decref(&instance);
#ifndef MRBC_ALLOC_LIBC
  mrbc_alloc_statistics(&after);
  if (after.used != before.used) abort();
#endif

#if MRBC_INSTANCE_DESTRUCTOR
  if (destructor_calls != 1) abort();
  puts("Instance destructor called once");
#else
  puts("Instance released with destructors disabled");
#endif
}
#endif

#ifdef CONFIG_MRUBYC_TEST_PARITY
static void check_legacy_bytecode_rejection(void)
{
  mrbc_vm *vm = mrbc_vm_open(NULL);
  if (!vm) abort();
  if (mrbc_load_mrb(vm, rite0300_hello) == 0 || mrbc_type(vm->exception) != MRBC_TT_EXCEPTION) abort();
  mrbc_print_vm_exception(vm);
  mrbc_decref(&vm->exception);
  mrbc_vm_close(vm);
}

static void check_runtime_options(void)
{
#if CONFIG_MRUBYC_STRING_SIZE_BITS == 32
  mrbc_value wide_string = mrbc_string_new(NULL, NULL, UINT16_MAX + 1);
  if (mrbc_string_size(&wide_string) != UINT16_MAX + 1) abort();
  mrbc_decref(&wide_string);
  puts("32-bit string length verified");
#endif
  void *small = mrbc_raw_alloc(1);
  if (mrbc_alloc_usable_size(small) < CONFIG_MRUBYC_MIN_MEMORY_BLOCK_SIZE - sizeof(uint32_t)) abort();
  mrbc_raw_free(small);

  struct MRBC_ALLOC_PROF profile;
  mrbc_alloc_start_profiling();
  void *allocation = mrbc_raw_alloc(512);
  mrbc_raw_free(allocation);
  mrbc_alloc_stop_profiling();
  mrbc_alloc_get_profiling(&profile);
  if (profile.max < profile.initial + 512 || profile.min != profile.initial) abort();

  static char keys[CONFIG_MRUBYC_KV_SIZE_INIT + 1][24];
  mrbc_kv_handle table;
  mrbc_kv_init_handle(NULL, &table, 0);
  for (int i = 0; i <= CONFIG_MRUBYC_KV_SIZE_INIT; ++i) {
    snprintf(keys[i], sizeof(keys[i]), "parity_key_%d", i);
    mrbc_sym id = mrbc_str_to_symid(keys[i]);
    if (id < 0) abort();
    mrbc_value value = mrbc_integer_value(i);
    if (mrbc_kv_set(&table, id, &value) != 0) abort();
    if (mrbc_integer(*mrbc_kv_get(&table, id)) != i) abort();
    if (i == 0 && table.data_size != CONFIG_MRUBYC_KV_SIZE_INIT) abort();
  }
  if (table.data_size != CONFIG_MRUBYC_KV_SIZE_INIT + CONFIG_MRUBYC_KV_SIZE_INCREMENT) abort();
  for (int i = 0; i <= CONFIG_MRUBYC_KV_SIZE_INIT; ++i) {
    mrbc_value *value = mrbc_kv_get(&table, mrbc_str_to_symid(keys[i]));
    if (!value || mrbc_integer(*value) != i) abort();
  }
  mrbc_kv_delete_data(&table);

  mrbc_tcb *task = mrbc_create_task(parity_bytecode, NULL);
  if (!task) abort();
  char name[CONFIG_MRUBYC_TASK_NAME_LEN + 2];
  memset(name, 'x', sizeof(name) - 1);
  name[sizeof(name) - 1] = '\0';
  mrbc_set_task_name(task, name);
  if (strlen(task->name) != CONFIG_MRUBYC_TASK_NAME_LEN) abort();
  puts("Running scheduled parity task");
  if (mrbc_run() != 0) abort();
  puts("Runtime options verified");

  task = mrbc_tcb_new(MAX_REGS_SIZE, MRBC_TASK_DEFAULT_STATE, MRBC_TASK_DEFAULT_PRIORITY);
  task->vm.flag_permanence = 1;
  if (!mrbc_create_task(unhandled_bytecode, task) || mrbc_run() == 0) abort();
  puts("Permanent task bypassed the teardown hook");
}
#endif

#if !defined(CONFIG_MRUBYC_TEST_PARITY) && !defined(CONFIG_MRUBYC_TEST_OOM) && \
    !defined(CONFIG_MRUBYC_TEST_EXCEPTION)
static const char console_payload[] = "sink-only\0payload";

struct console_sample {
  char bytes[sizeof(console_payload) - 1];
  size_t length;
  int fd;
};

static struct console_sample sink_output;

static void capture_console(int fd, const void *bytes, int nbytes)
{
  struct console_sample *output = &sink_output;
  const size_t length = (size_t)nbytes;
  output->fd = fd;
  output->length = length;
  if (length <= sizeof(output->bytes)) memcpy(output->bytes, bytes, length);
}

static void check_write_handler(void)
{
  sink_output = (struct console_sample){0};
  mrbc_hal_set_write_handler(capture_console);
  mrbc_nprint(console_payload, sizeof(sink_output.bytes));
  if (sink_output.fd != 1 || sink_output.length != sizeof(sink_output.bytes) ||
      memcmp(sink_output.bytes, console_payload, sizeof(sink_output.bytes))) abort();
  static const char stderr_message[] = "sink-stderr";
  if (mrbc_hal_write(2, stderr_message, sizeof(stderr_message) - 1) !=
      sizeof(stderr_message) - 1 || sink_output.fd != 2 ||
      sink_output.length != sizeof(stderr_message) - 1 ||
      memcmp(sink_output.bytes, stderr_message, sizeof(stderr_message) - 1)) abort();
  puts("Console stderr captured");
  mrbc_hal_set_write_handler(NULL);
  mrbc_print("Console default restored\n");
}
#endif

void app_main(void)
{
  mrbc_init(pool, sizeof(pool));
#if defined(CONFIG_MRUBYC_TEST_PARITY) || !MRBC_INSTANCE_DESTRUCTOR
  check_instance_release();
#endif
#ifdef CONFIG_MRUBYC_NAN_BOXING
  mrbc_value integer = mrbc_integer_value(42);
  mrbc_value floating_point = mrbc_float_value(NULL, 1.5);
  if (mrbc_type(integer) != MRBC_TT_INTEGER || mrbc_integer(integer) != 42 ||
      mrbc_type(floating_point) != MRBC_TT_FLOAT || mrbc_float(floating_point) != 1.5) abort();
  puts("NaN boxing values verified");
#endif
#if defined(CONFIG_MRUBYC_TEST_PARITY)
  check_legacy_bytecode_rejection();
  check_runtime_options();
#elif defined(CONFIG_MRUBYC_TEST_OOM)
  puts("Triggering pool exhaustion");
  (void)mrbc_raw_alloc(sizeof(pool));
  puts("Pool exhaustion returned unexpectedly");
#elif defined(CONFIG_MRUBYC_TEST_EXCEPTION)
  puts("Triggering unhandled exception");
  if (!mrbc_create_task(unhandled_bytecode, NULL) || mrbc_run() == 0) abort();
  puts("Scheduler returned the exception status");
#else
  check_write_handler();
  if (!mrbc_create_task(hello_bytecode, NULL)) abort();
  if (mrbc_run() != 0) abort();
#endif
}
