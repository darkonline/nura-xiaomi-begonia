/*
 * Driver for the FPC1511 fingerprint sensor of the Xiaomi Redmi Note 8 Pro
 * (begonia) through the fpcd service.
 *
 * The sensor sits on SPI and its stock matcher only exists as an FPC
 * trusted application; on begonia the fpcd service runs that application
 * as a normal process and keeps the templates. This driver talks to fpcd
 * over a Unix socket with a line protocol (see fpcd.c) and is a
 * "match on chip" device with storage: prints carry the fpcd template id.
 *
 * The device appears when FP_BEGONIA_FPC names the fpcd socket in the
 * environment of the libfprint user (fprintd).
 *
 * Copyright (C) 2026 begonia project
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 */

#define FP_COMPONENT "begonia_fpc"

#include "drivers_api.h"
#include <stdio.h>
#include <gio/gunixsocketaddress.h>

#define BEGONIA_FPC_STAGES 12

struct _FpiDeviceBegoniaFpc
{
  FpDevice          parent;
  GSocketConnection *conn;
  GDataInputStream *in;
  GOutputStream    *out;
  GCancellable     *io_cancel;
  gint              stages;
  gboolean          cancel_sent;
};

G_DECLARE_FINAL_TYPE (FpiDeviceBegoniaFpc, fpi_device_begonia_fpc, FPI, DEVICE_BEGONIA_FPC, FpDevice)
G_DEFINE_TYPE (FpiDeviceBegoniaFpc, fpi_device_begonia_fpc, FP_TYPE_DEVICE)

static void read_next (FpiDeviceBegoniaFpc *self);

static gboolean
send_line (FpiDeviceBegoniaFpc *self, const gchar *line)
{
  g_autofree gchar *l = g_strconcat (line, "\n", NULL);
  g_autoptr(GError) error = NULL;

  fp_dbg ("> %s", line);
  if (!self->out ||
      !g_output_stream_write_all (self->out, l, strlen (l), NULL, NULL, &error))
    {
      fp_warn ("fpcd write failed: %s", error ? error->message : "not connected");
      return FALSE;
    }
  return TRUE;
}

static FpPrint *
print_for_id (FpDevice *dev, FpPrint *template, guint32 id)
{
  FpPrint *print = template ? g_object_ref (template) : fp_print_new (dev);

  fpi_print_set_type (print, FPI_PRINT_RAW);
  fpi_print_set_device_stored (print, TRUE);
  g_object_set (print, "fpi-data", g_variant_new ("(u)", id), NULL);
  return print;
}

static gboolean
id_of_print (FpPrint *print, guint32 *id)
{
  g_autoptr(GVariant) data = NULL;

  g_object_get (print, "fpi-data", &data, NULL);
  if (!data || !g_variant_is_of_type (data, G_VARIANT_TYPE ("(u)")))
    return FALSE;
  g_variant_get (data, "(u)", id);
  return TRUE;
}

static void
start (FpiDeviceBegoniaFpc *self, const gchar *line)
{
  self->stages = 0;
  self->cancel_sent = FALSE;
  if (!send_line (self, line))
    fpi_device_action_error (FP_DEVICE (self), fpi_device_error_new (FP_DEVICE_ERROR_PROTO));
}

/* one reply line from fpcd for the current action */
static void
handle_line (FpiDeviceBegoniaFpc *self, const gchar *line)
{
  FpDevice *dev = FP_DEVICE (self);
  FpiDeviceAction action = fpi_device_get_current_action (dev);
  guint32 id = 0;

  fp_dbg ("< %s (action %d)", line, action);

  if (g_str_equal (line, "FINGER_DOWN"))
    {
      fpi_device_report_finger_status_changes (dev, FP_FINGER_STATUS_PRESENT, FP_FINGER_STATUS_NEEDED);
      return;
    }
  if (g_str_equal (line, "FINGER_UP"))
    {
      fpi_device_report_finger_status_changes (dev, FP_FINGER_STATUS_NONE, FP_FINGER_STATUS_PRESENT);
      if (action == FPI_DEVICE_ACTION_ENROLL || action == FPI_DEVICE_ACTION_VERIFY ||
          action == FPI_DEVICE_ACTION_IDENTIFY)
        fpi_device_report_finger_status_changes (dev, FP_FINGER_STATUS_NEEDED, FP_FINGER_STATUS_NONE);
      return;
    }
  if (g_str_equal (line, "CANCELLED"))
    {
      if (action != FPI_DEVICE_ACTION_NONE)
        fpi_device_action_error (dev, g_error_new_literal (G_IO_ERROR, G_IO_ERROR_CANCELLED, "Cancelled"));
      return;
    }
  if (g_str_has_prefix (line, "ERROR"))
    {
      if (action != FPI_DEVICE_ACTION_NONE)
        fpi_device_action_error (dev, fpi_device_error_new_msg (FP_DEVICE_ERROR_GENERAL, "fpcd: %s", line));
      return;
    }

  switch (action)
    {
    case FPI_DEVICE_ACTION_ENROLL:
      if (g_str_has_prefix (line, "PROGRESS"))
        {
          self->stages++;
          fpi_device_enroll_progress (dev, MIN (self->stages, BEGONIA_FPC_STAGES - 1), NULL, NULL);
        }
      else if (g_str_has_prefix (line, "RETRY"))
        {
          FpDeviceRetry r = strstr (line, "duplicate") ? FP_DEVICE_RETRY_CENTER_FINGER :
                            strstr (line, "capture") ? FP_DEVICE_RETRY_TOO_SHORT :
                            FP_DEVICE_RETRY_GENERAL;
          fpi_device_enroll_progress (dev, self->stages, NULL, fpi_device_retry_new (r));
        }
      else if (sscanf (line, "DONE %u", &id) == 1)
        {
          FpPrint *template = NULL;

          fpi_device_get_enroll_data (dev, &template);
          fpi_device_enroll_progress (dev, BEGONIA_FPC_STAGES, NULL, NULL);
          fpi_device_enroll_complete (dev, print_for_id (dev, template, id), NULL);
        }
      break;

    case FPI_DEVICE_ACTION_VERIFY:
    case FPI_DEVICE_ACTION_IDENTIFY:
      /* RETRY lines: fpcd keeps waiting for a better touch by itself */
      if (sscanf (line, "MATCH %u", &id) == 1 || g_str_equal (line, "NOMATCH"))
        {
          gboolean matched = g_str_has_prefix (line, "MATCH");
          g_autoptr(FpPrint) scan = matched ? print_for_id (dev, NULL, id) : NULL;

          if (action == FPI_DEVICE_ACTION_VERIFY)
            {
              FpPrint *want = NULL;
              guint32 want_id;

              fpi_device_get_verify_data (dev, &want);
              matched = matched && id_of_print (want, &want_id) && want_id == id;
              fpi_device_verify_report (dev, matched ? FPI_MATCH_SUCCESS : FPI_MATCH_FAIL,
                                        scan ? g_object_ref (scan) : NULL, NULL);
              fpi_device_verify_complete (dev, NULL);
            }
          else
            {
              GPtrArray *prints = NULL;
              FpPrint *match = NULL;

              fpi_device_get_identify_data (dev, &prints);
              for (guint i = 0; matched && prints && i < prints->len; i++)
                {
                  guint32 pid;
                  FpPrint *p = g_ptr_array_index (prints, i);
                  if (id_of_print (p, &pid) && pid == id)
                    {
                      match = p;
                      break;
                    }
                }
              fpi_device_identify_report (dev, match, scan ? g_object_ref (scan) : NULL, NULL);
              fpi_device_identify_complete (dev, NULL);
            }
        }
      break;

    case FPI_DEVICE_ACTION_LIST:
      if (g_str_has_prefix (line, "IDS"))
        {
          g_auto(GStrv) w = g_strsplit (line, " ", -1);
          GPtrArray *prints = g_ptr_array_new_with_free_func (g_object_unref);

          for (guint i = 2; w[1] && w[i]; i++)
            g_ptr_array_add (prints, print_for_id (dev, NULL, strtoul (w[i], NULL, 10)));
          fpi_device_list_complete (dev, prints, NULL);
        }
      break;

    case FPI_DEVICE_ACTION_DELETE:
      if (g_str_equal (line, "OK"))
        fpi_device_delete_complete (dev, NULL);
      break;

    case FPI_DEVICE_ACTION_CLEAR_STORAGE:
      if (g_str_equal (line, "OK"))
        fpi_device_clear_storage_complete (dev, NULL);
      break;

    case FPI_DEVICE_ACTION_NONE:
    case FPI_DEVICE_ACTION_PROBE:
    case FPI_DEVICE_ACTION_OPEN:
    case FPI_DEVICE_ACTION_CLOSE:
    case FPI_DEVICE_ACTION_CAPTURE:
    default:
      break;
    }
}

static void
read_done (GObject *src, GAsyncResult *res, gpointer user_data)
{
  FpiDeviceBegoniaFpc *self = user_data;
  g_autoptr(GError) error = NULL;
  g_autofree gchar *line = g_data_input_stream_read_line_finish (G_DATA_INPUT_STREAM (src), res, NULL, &error);

  if (g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
    {
      g_object_unref (self);
      return;
    }
  if (!line)
    {
      fp_warn ("fpcd connection lost: %s", error ? error->message : "EOF");
      if (fpi_device_get_current_action (FP_DEVICE (self)) != FPI_DEVICE_ACTION_NONE)
        fpi_device_action_error (FP_DEVICE (self), fpi_device_error_new (FP_DEVICE_ERROR_PROTO));
      g_object_unref (self);
      return;
    }
  handle_line (self, line);
  if (self->in)
    read_next (self);
  g_object_unref (self);
}

static void
read_next (FpiDeviceBegoniaFpc *self)
{
  g_data_input_stream_read_line_async (self->in, G_PRIORITY_DEFAULT, self->io_cancel,
                                       read_done, g_object_ref (self));
}

static void
dev_open (FpDevice *dev)
{
  FpiDeviceBegoniaFpc *self = FPI_DEVICE_BEGONIA_FPC (dev);
  const gchar *path = fpi_device_get_virtual_env (dev);
  g_autoptr(GSocketClient) client = g_socket_client_new ();
  g_autoptr(GSocketAddress) addr = g_unix_socket_address_new (path);
  GError *error = NULL;

  self->conn = g_socket_client_connect (client, G_SOCKET_CONNECTABLE (addr), NULL, &error);
  if (!self->conn)
    {
      fpi_device_open_complete (dev, fpi_device_error_new_msg (FP_DEVICE_ERROR_GENERAL,
                                                               "fpcd at %s: %s", path, error->message));
      g_error_free (error);
      return;
    }
  self->in = g_data_input_stream_new (g_io_stream_get_input_stream (G_IO_STREAM (self->conn)));
  g_data_input_stream_set_newline_type (self->in, G_DATA_STREAM_NEWLINE_TYPE_LF);
  self->out = g_io_stream_get_output_stream (G_IO_STREAM (self->conn));
  self->io_cancel = g_cancellable_new ();
  read_next (self);
  fpi_device_open_complete (dev, NULL);
}

static void
dev_close (FpDevice *dev)
{
  FpiDeviceBegoniaFpc *self = FPI_DEVICE_BEGONIA_FPC (dev);

  g_cancellable_cancel (self->io_cancel);
  g_clear_object (&self->io_cancel);
  g_clear_object (&self->in);
  self->out = NULL;
  if (self->conn)
    g_io_stream_close (G_IO_STREAM (self->conn), NULL, NULL);
  g_clear_object (&self->conn);
  fpi_device_close_complete (dev, NULL);
}

static void
dev_enroll (FpDevice *dev)
{
  fpi_device_report_finger_status (dev, FP_FINGER_STATUS_NEEDED);
  start (FPI_DEVICE_BEGONIA_FPC (dev), "ENROLL");
}

static void
dev_verify (FpDevice *dev)
{
  fpi_device_report_finger_status (dev, FP_FINGER_STATUS_NEEDED);
  start (FPI_DEVICE_BEGONIA_FPC (dev), "IDENTIFY");
}

static void
dev_identify (FpDevice *dev)
{
  fpi_device_report_finger_status (dev, FP_FINGER_STATUS_NEEDED);
  start (FPI_DEVICE_BEGONIA_FPC (dev), "IDENTIFY");
}

static void
dev_list (FpDevice *dev)
{
  start (FPI_DEVICE_BEGONIA_FPC (dev), "LIST");
}

static void
dev_delete (FpDevice *dev)
{
  FpPrint *print = NULL;
  guint32 id;
  g_autofree gchar *l = NULL;

  fpi_device_get_delete_data (dev, &print);
  if (!id_of_print (print, &id))
    {
      fpi_device_delete_complete (dev, fpi_device_error_new (FP_DEVICE_ERROR_DATA_INVALID));
      return;
    }
  l = g_strdup_printf ("DELETE %u", id);
  start (FPI_DEVICE_BEGONIA_FPC (dev), l);
}

static void
dev_clear_storage (FpDevice *dev)
{
  start (FPI_DEVICE_BEGONIA_FPC (dev), "CLEAR");
}

static void
dev_cancel (FpDevice *dev)
{
  FpiDeviceBegoniaFpc *self = FPI_DEVICE_BEGONIA_FPC (dev);

  if (!self->cancel_sent)
    {
      self->cancel_sent = TRUE;
      send_line (self, "CANCEL");
    }
}

static void
dev_probe (FpDevice *dev)
{
  fpi_device_probe_complete (dev, "begonia-fpc1511", "FPC1511 (Redmi Note 8 Pro)", NULL);
}

static void
fpi_device_begonia_fpc_init (FpiDeviceBegoniaFpc *self)
{
}

static const FpIdEntry id_table[] = {
  { .virtual_envvar = "FP_BEGONIA_FPC" },
  { .virtual_envvar = NULL }
};

static void
fpi_device_begonia_fpc_class_init (FpiDeviceBegoniaFpcClass *klass)
{
  FpDeviceClass *dev_class = FP_DEVICE_CLASS (klass);

  dev_class->id = FP_COMPONENT;
  dev_class->full_name = "FPC1511 via fpcd (Xiaomi Redmi Note 8 Pro)";
  dev_class->type = FP_DEVICE_TYPE_VIRTUAL;
  dev_class->id_table = id_table;
  dev_class->nr_enroll_stages = BEGONIA_FPC_STAGES;
  dev_class->scan_type = FP_SCAN_TYPE_PRESS;
  dev_class->temp_hot_seconds = -1;

  dev_class->probe = dev_probe;
  dev_class->open = dev_open;
  dev_class->close = dev_close;
  dev_class->enroll = dev_enroll;
  dev_class->verify = dev_verify;
  dev_class->identify = dev_identify;
  dev_class->list = dev_list;
  dev_class->delete = dev_delete;
  dev_class->clear_storage = dev_clear_storage;
  dev_class->cancel = dev_cancel;

  fpi_device_class_auto_initialize_features (dev_class);
}
