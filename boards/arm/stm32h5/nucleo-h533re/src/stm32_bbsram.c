/****************************************************************************
 * boards/arm/stm32h5/nucleo-h533re/src/stm32_bbsram.c
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Licensed to the Apache Software Foundation (ASF) under one or more
 * contributor license agreements.  See the NOTICE file distributed with
 * this work for additional information regarding copyright ownership.  The
 * ASF licenses this file to you under the Apache License, Version 2.0 (the
 * "License"); you may not use this file except in compliance with the
 * License.  You may obtain a copy of the License at
 *
 *   http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS, WITHOUT
 * WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.  See the
 * License for the specific language governing permissions and limitations
 * under the License.
 *
 ****************************************************************************/

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdint.h>
#include <string.h>
#include <fcntl.h>
#include <errno.h>
#include <syslog.h>
#include <time.h>

#include <nuttx/arch.h>
#include <nuttx/board.h>
#include <nuttx/irq.h>
#include <nuttx/sched.h>
#include <nuttx/fs/fs.h>

#include "arm_internal.h"
#include "stm32_bbsram.h"
#include "nucleo-h533re.h"

#ifdef HAVE_BBSRAM

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Two files: /dev/bbsram0 (256 bytes of user data) and /dev/bbsram1 (the
 * rest of the backup SRAM, used for the crash dump if enabled).
 */

#define BBSRAM_PATH          "/dev/bbsram"
#define BBSRAM_SIZE_FN0      256
#define BBSRAM_SIZE_FN1      (-1)

#define CRASHDUMP_FILENO     1
#define CRASHDUMP_PATH       "/dev/bbsram1"

/* Upper bound of the crash dump: what is left after file 0 and two file
 * headers (at most 32 bytes each).  stm32_bbsram_savepanic() truncates
 * the dump to the real file size.
 */

#define BBSRAM_HEADER_MAX    32
#define CRASHDUMP_SIZE       (STM32_BBSRAM_SIZE - BBSRAM_SIZE_FN0 - \
                              2 * BBSRAM_HEADER_MAX)

#define MAX_FILE_PATH_LENGTH 32

/****************************************************************************
 * Private Types
 ****************************************************************************/

#ifdef CONFIG_STM32_SAVE_CRASHDUMP

/* What is present in the dump */

enum crashdump_flags_e
{
  REGS_PRESENT          = 0x01, /* regs[] is valid */
  USERSTACK_PRESENT     = 0x02, /* ustack[] is valid */
  INTSTACK_VALID        = 0x04, /* Crash in interrupt context */
  INVALID_USERSTACK_PTR = 0x20, /* User sp out of the task stack */
};

struct crashdump_stack_s
{
  uint32_t sp;
  uint32_t top;
  uint32_t size;
};

struct crashdump_info_s
{
  uint32_t flags;                      /* See enum crashdump_flags_e */
  uint32_t current_regs;               /* Address of the register context */
  int32_t  lineno;                     /* __LINE__ of the assertion */
  int32_t  pid;                        /* Process ID */
  struct crashdump_stack_s user;       /* Task stack */
  struct crashdump_stack_s interrupt;  /* Interrupt stack */
  uint32_t regs[XCPTCONTEXT_REGS];     /* Register context */

  /* End of __FILE__ and task name */

  char     filename[MAX_FILE_PATH_LENGTH];
  char     name[CONFIG_TASK_NAME_SIZE + 1];
};

#define CRASHDUMP_STACK_WORDS \
  ((CRASHDUMP_SIZE - sizeof(struct crashdump_info_s)) / sizeof(uint32_t))

struct crashdump_s
{
  struct crashdump_info_s info;
  uint32_t ustack[CRASHDUMP_STACK_WORDS]; /* Task stack from sp upwards */
};

#endif /* CONFIG_STM32_SAVE_CRASHDUMP */

/****************************************************************************
 * Private Data
 ****************************************************************************/

#ifdef CONFIG_STM32_SAVE_CRASHDUMP
static struct crashdump_s g_crashdump;
#endif

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/****************************************************************************
 * Name: crashdump_report
 *
 * Description:
 *   Report a crash dump saved before the last reset.  The dump is kept
 *   until /dev/bbsram1 is removed, which also arms it again.
 *
 ****************************************************************************/

#ifdef CONFIG_STM32_SAVE_CRASHDUMP
static void crashdump_report(void)
{
  struct bbsramd_s desc;
  struct file filep;
  struct tm tm;
  time_t sec;
  char buf[24];
  int ret;

  ret = file_open(&filep, CRASHDUMP_PATH, O_RDONLY);
  if (ret < 0)
    {
      return;
    }

  ret = file_ioctl(&filep, STM32_BBSRAM_GETDESC_IOCTL,
                   (unsigned long)((uintptr_t)&desc));
  file_close(&filep);

  if (ret < 0 || (desc.lastwrite.tv_sec == 0 && desc.lastwrite.tv_nsec == 0))
    {
      return;
    }

  sec = desc.lastwrite.tv_sec;
  gmtime_r(&sec, &tm);
  strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm);

  syslog(LOG_EMERG, "Crash dump in %s (%u bytes, %s, CRC %s), "
         "remove it to arm the next dump\n", CRASHDUMP_PATH,
         (unsigned int)desc.len, buf,
         (desc.flags & BBSRAM_CRC_VALID) ? "ok" : "bad");
}
#endif

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_bbsram_setup
 *
 * Description:
 *   Register the backup SRAM files /dev/bbsram0 and /dev/bbsram1.
 *
 ****************************************************************************/

int stm32_bbsram_setup(void)
{
  int sizes[] =
  {
    BBSRAM_SIZE_FN0, BBSRAM_SIZE_FN1, 0
  };

  int ret;

  ret = stm32_bbsraminitialize(BBSRAM_PATH, sizes);
  if (ret < 0)
    {
      return ret;
    }

#ifdef CONFIG_STM32_SAVE_CRASHDUMP
  crashdump_report();
#endif

  return OK;
}

/****************************************************************************
 * Name: board_crashdump
 *
 * Description:
 *   Save the context of the crash in /dev/bbsram1.
 *
 ****************************************************************************/

#ifdef CONFIG_STM32_SAVE_CRASHDUMP
void board_crashdump(uintptr_t sp, struct tcb_s *tcb,
                     const char *filename, int lineno,
                     const char *msg, void *regs)
{
  struct crashdump_info_s *info = &g_crashdump.info;
  uint32_t *ps;
  size_t nwords;
  int ret;

  UNUSED(msg);

  enter_critical_section();

  memset(&g_crashdump, 0, sizeof(g_crashdump));

  info->lineno       = lineno;
  info->pid          = tcb->pid;
  info->current_regs = (uintptr_t)regs;

  if (filename != NULL)
    {
      size_t len = strlen(filename);

      if (len >= sizeof(info->filename))
        {
          filename += len - sizeof(info->filename) + 1;
        }

      strlcpy(info->filename, filename, sizeof(info->filename));
    }

  strlcpy(info->name, get_task_name(tcb), sizeof(info->name));

  if (regs != NULL)
    {
      memcpy(info->regs, regs, sizeof(info->regs));
      info->flags |= REGS_PRESENT;
    }

#if CONFIG_ARCH_INTERRUPTSTACK > 3
  info->interrupt.top  = up_get_intstackbase(this_cpu()) + INTSTACK_SIZE;
  info->interrupt.size = INTSTACK_SIZE;
#endif

  if (up_interrupt_context() && regs != NULL)
    {
      /* sp is on the interrupt stack, the task sp is in the context */

      info->interrupt.sp = sp;
      info->user.sp      = up_getusrsp(regs);
      info->flags       |= INTSTACK_VALID;
    }
  else
    {
      info->user.sp = sp;
    }

  info->user.top  = (uint32_t)(uintptr_t)tcb->stack_base_ptr +
                    tcb->adj_stack_size;
  info->user.size = tcb->adj_stack_size;

  /* Save the task stack from sp up to its top, as far as it fits */

  if (info->user.sp <= info->user.top &&
      info->user.sp > info->user.top - info->user.size)
    {
      ps     = (uint32_t *)(uintptr_t)(info->user.sp & ~3);
      nwords = (info->user.top - (uintptr_t)ps) / sizeof(uint32_t);
      if (nwords > CRASHDUMP_STACK_WORDS)
        {
          nwords = CRASHDUMP_STACK_WORDS;
        }

      memcpy(g_crashdump.ustack, ps, nwords * sizeof(uint32_t));
      info->flags |= USERSTACK_PRESENT;
    }
  else
    {
      info->flags |= INVALID_USERSTACK_PTR;
    }

  ret = stm32_bbsram_savepanic(CRASHDUMP_FILENO, (uint8_t *)&g_crashdump,
                               sizeof(g_crashdump));
  if (ret < 0)
    {
      /* Not saved: no file, or the previous dump was not removed */

      arm_lowputc('!');
    }
}
#endif /* CONFIG_STM32_SAVE_CRASHDUMP */

#endif /* HAVE_BBSRAM */
