/*
 * ngfd-plugin-droid-vibrator - AIDL IVibrator backend
 *
 * Drives the Android vibrator HAL (android.hardware.vibrator.IVibrator/default
 * on /dev/binder) through libgbinder. Android 12+ vendors ship only this AIDL
 * service; there is no libhardware vibrator module and, on some devices such
 * as the Nothing Phone (3a), no usable sysfs or force-feedback path either
 * (its RT6010 haptic chip is driven by the vendor's RichTap HAL).
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 */

#include "implementation.h"

#include <ngf/proplist.h>
#include <ngf/log.h>

#include <gbinder.h>

#define VIBRATOR_DEVICE   "/dev/binder"
#define VIBRATOR_SERVICE  "android.hardware.vibrator.IVibrator/default"
#define VIBRATOR_IFACE    "android.hardware.vibrator.IVibrator"

/* MUST be in the same order as the methods in IVibrator.aidl. */
enum {
    VIBRATOR_GET_CAPABILITIES = GBINDER_FIRST_CALL_TRANSACTION,
    VIBRATOR_OFF,
    VIBRATOR_ON,
};

static GBinderServiceManager *sm;
static GBinderRemoteObject *remote;
static GBinderClient *client;

static void release (void)
{
    gbinder_client_unref (client), client = NULL;
    gbinder_remote_object_unref (remote), remote = NULL;
    gbinder_servicemanager_unref (sm), sm = NULL;
}

static gboolean connect_service (void)
{
    int status = 0;

    if (client && !gbinder_remote_object_is_dead (remote))
        return TRUE;

    release ();

    sm = gbinder_servicemanager_new (VIBRATOR_DEVICE);
    if (!sm) {
        N_WARNING (LOG_CAT "no service manager on %s", VIBRATOR_DEVICE);
        return FALSE;
    }

    remote = gbinder_servicemanager_get_service_sync (sm, VIBRATOR_SERVICE, &status);
    if (!remote) {
        N_WARNING (LOG_CAT "%s not available (%d)", VIBRATOR_SERVICE, status);
        release ();
        return FALSE;
    }
    gbinder_remote_object_ref (remote);

    client = gbinder_client_new (remote, VIBRATOR_IFACE);
    if (!client) {
        release ();
        return FALSE;
    }

    N_DEBUG (LOG_CAT "connected to %s", VIBRATOR_SERVICE);
    return TRUE;
}

static void transact (guint32 code, gint32 timeout_ms, gboolean with_args)
{
    GBinderLocalRequest *req;
    GBinderRemoteReply *reply;
    GBinderWriter writer;
    int status = 0;

    if (!connect_service ())
        return;

    req = gbinder_client_new_request (client);
    if (with_args) {
        gbinder_local_request_init_writer (req, &writer);
        gbinder_writer_append_int32 (&writer, timeout_ms);
        /* No IVibratorCallback: we do not need the completion notice. */
        gbinder_writer_append_local_object (&writer, NULL);
    }

    reply = gbinder_client_transact_sync_reply (client, code, req, &status);
    gbinder_local_request_unref (req);

    if (status != GBINDER_STATUS_OK) {
        N_WARNING (LOG_CAT "IVibrator transaction %u failed: %d", code, status);
        /* The HAL may have restarted; reconnect on the next call. */
        release ();
    } else {
        GBinderReader reader;
        gint32 exception = 0;

        gbinder_remote_reply_init_reader (reply, &reader);
        if (gbinder_reader_read_int32 (&reader, &exception) && exception != 0)
            N_WARNING (LOG_CAT "IVibrator transaction %u: exception %d", code, exception);
    }

    gbinder_remote_reply_unref (reply);
}

int h_vibrator_open (const NProplist *properties)
{
    (void) properties;

    /* Do not fail ngfd's start if the HAL is not up yet: connect lazily. */
    if (!connect_service ())
        N_WARNING (LOG_CAT "vibrator HAL not reachable yet, will retry on use");
    return 0;
}

void h_vibrator_close (void)
{
    release ();
}

void h_vibrator_on (uint32_t timeout_ms)
{
    transact (VIBRATOR_ON, (gint32) timeout_ms, TRUE);
}

void h_vibrator_off (void)
{
    transact (VIBRATOR_OFF, 0, FALSE);
}
