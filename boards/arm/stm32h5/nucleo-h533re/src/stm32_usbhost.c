/****************************************************************************
 * boards/arm/stm32h5/nucleo-h533re/src/stm32_usbhost.c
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

#include <stdbool.h>
#include <errno.h>
#include <nuttx/debug.h>

#include <nuttx/kthread.h>
#include <nuttx/usb/usbhost.h>

#include "stm32_usbdrdhost.h"
#include "nucleo-h533re.h"

#ifdef HAVE_USBHOST

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#ifndef CONFIG_USBHOST_DEFPRIO
#  define CONFIG_USBHOST_DEFPRIO 100
#endif

#ifndef CONFIG_USBHOST_STACKSIZE
#  define CONFIG_USBHOST_STACKSIZE 2048
#endif

/****************************************************************************
 * Private Data
 ****************************************************************************/

static struct usbhost_connection_s *g_usbconn;

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/****************************************************************************
 * Name: usbhost_waiter
 *
 * Description:
 *   Wait for USB devices to be connected and enumerate them.
 *
 ****************************************************************************/

static int usbhost_waiter(int argc, char *argv[])
{
  struct usbhost_hubport_s *hport;

  for (; ; )
    {
      /* Wait for the device to change state */

      DEBUGVERIFY(CONN_WAIT(g_usbconn, &hport));
      uinfo("%s\n", hport->connected ? "connected" : "disconnected");

      /* Enumerate a newly connected device */

      if (hport->connected)
        {
          CONN_ENUMERATE(g_usbconn, hport);
        }
    }

  return 0;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: stm32_usbhost_initialize
 *
 * Description:
 *   Register the USB host class drivers, initialize the USB host controller
 *   and start the thread that enumerates the connected devices.
 *
 ****************************************************************************/

int stm32_usbhost_initialize(void)
{
  int ret;

#ifdef CONFIG_USBHOST_HUB
  ret = usbhost_hub_initialize();
  if (ret < 0)
    {
      uerr("ERROR: usbhost_hub_initialize() failed: %d\n", ret);
    }
#endif

#ifdef CONFIG_USBHOST_MSC
  ret = usbhost_msc_initialize();
  if (ret < 0)
    {
      uerr("ERROR: usbhost_msc_initialize() failed: %d\n", ret);
    }
#endif

#ifdef CONFIG_USBHOST_HIDKBD
  ret = usbhost_kbdinit();
  if (ret < 0)
    {
      uerr("ERROR: usbhost_kbdinit() failed: %d\n", ret);
    }
#endif

#ifdef CONFIG_USBHOST_CDCACM
  ret = usbhost_cdcacm_initialize();
  if (ret < 0)
    {
      uerr("ERROR: usbhost_cdcacm_initialize() failed: %d\n", ret);
    }
#endif

  g_usbconn = stm32_usbdrdhost_initialize();
  if (g_usbconn == NULL)
    {
      return -ENODEV;
    }

  ret = kthread_create("usbhost", CONFIG_USBHOST_DEFPRIO,
                       CONFIG_USBHOST_STACKSIZE, usbhost_waiter, NULL);
  return ret < 0 ? -ENOEXEC : OK;
}

/****************************************************************************
 * Name: stm32_usbdrdhost_vbusdrive
 *
 * Description:
 *   Enable or disable the VBUS supply of the USB port.  The board has no
 *   VBUS switch: the 5 V supply of a connected device must be provided
 *   externally.
 *
 ****************************************************************************/

void stm32_usbdrdhost_vbusdrive(int port, bool enable)
{
}

#endif /* HAVE_USBHOST */
