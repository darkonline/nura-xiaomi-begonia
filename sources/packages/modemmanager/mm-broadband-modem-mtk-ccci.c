/* -*- Mode: C; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */
/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * MediaTek modem behind the mainline CCCI driver: a generic AT modem whose
 * data bearers need the +EIF handshake (see mm-broadband-bearer-mtk-ccci.c)
 * and whose incoming calls must be approved over MIPC (see
 * mm-mtk-ccci-mipc.c).
 *
 * Copyright (C) 2026 Jan Benedikt <karagos01@gmail.com>
 */

#include <config.h>

#include <stdio.h>
#include <string.h>

#include <ModemManager.h>
#define _LIBMM_INSIDE_MM
#include <libmm-glib.h>

#include "mm-broadband-modem-mtk-ccci.h"
#include "mm-broadband-bearer-mtk-ccci.h"
#include "mm-base-modem-at.h"
#include "mm-call-at.h"
#include "mm-iface-modem.h"
#include "mm-iface-modem-3gpp.h"
#include "mm-iface-modem-3gpp-profile-manager.h"
#include "mm-iface-modem-3gpp-ussd.h"
#include "mm-iface-modem-voice.h"
#include "mm-log-object.h"
#include "mm-modem-helpers.h"
#include "mm-mtk-ccci-mipc.h"

/* the MIPC channel the stock RIL does not use for its own session */
#define MIPC_CALL_PORT "/dev/ccci_mipc0"

static void iface_modem_init                      (MMIfaceModemInterface                   *iface);
static void iface_modem_3gpp_init                 (MMIfaceModem3gppInterface               *iface);
static void iface_modem_3gpp_profile_manager_init (MMIfaceModem3gppProfileManagerInterface *iface);
static void iface_modem_voice_init                (MMIfaceModemVoiceInterface              *iface);
static void iface_modem_3gpp_ussd_init            (MMIfaceModem3gppUssdInterface           *iface);

static MMIfaceModem3gppInterface               *iface_modem_3gpp_parent;
static MMIfaceModem3gppProfileManagerInterface *iface_modem_3gpp_profile_manager_parent;
static MMIfaceModemVoiceInterface              *iface_modem_voice_parent;
static MMIfaceModem3gppUssdInterface           *iface_modem_3gpp_ussd_parent;

G_DEFINE_TYPE_EXTENDED (MMBroadbandModemMtkCcci, mm_broadband_modem_mtk_ccci, MM_TYPE_BROADBAND_MODEM, 0,
                        G_IMPLEMENT_INTERFACE (MM_TYPE_IFACE_MODEM, iface_modem_init)
                        G_IMPLEMENT_INTERFACE (MM_TYPE_IFACE_MODEM_3GPP, iface_modem_3gpp_init)
                        G_IMPLEMENT_INTERFACE (MM_TYPE_IFACE_MODEM_3GPP_PROFILE_MANAGER, iface_modem_3gpp_profile_manager_init)
                        G_IMPLEMENT_INTERFACE (MM_TYPE_IFACE_MODEM_VOICE, iface_modem_voice_init)
                        G_IMPLEMENT_INTERFACE (MM_TYPE_IFACE_MODEM_3GPP_USSD, iface_modem_3gpp_ussd_init))

/*****************************************************************************/
/* USSD encoding (3GPP USSD interface)
 *
 * With AT+CSCS="UCS2" ModemManager sends the request as UCS2 hex
 * (AT+CUSD=1,"002A0031003000300023",15) and the MT6785 modem gives
 * '+CUSD: 2, "USSD error"'. The same modem takes the plain request
 * (AT+CUSD=1,"*100#",15) whatever the charset, and answers in UCS2 hex
 * with its DCS (72), which the parent decoder handles. Send plain text
 * when the request is printable ASCII without quotes (USSD codes are). */

static gchar *
modem_3gpp_ussd_encode (MMIfaceModem3gppUssd  *self,
                        const gchar           *command,
                        guint                 *scheme,
                        GError               **error)
{
    const gchar *c;

    for (c = command; *c; c++) {
        if (*c < 0x20 || *c > 0x7e || *c == '"')
            return iface_modem_3gpp_ussd_parent->encode (self, command, scheme, error);
    }
    *scheme = MM_MODEM_GSM_USSD_SCHEME_7BIT;
    return g_strdup (command);
}

/*****************************************************************************/
/* Operator name (3GPP interface)
 *
 * Right after registration the MT6785 modem answers +COPS=3,0;+COPS? with
 * the numeric MCC/MNC in place of the name (the name is resolved a little
 * later), and ModemManager only reloads it on the next registration
 * change: the UI kept showing "28301". When the name comes back numeric,
 * reload the registration info again after a while (a few times). */

#define OPERATOR_NAME_RETRY_SECONDS 15
#define OPERATOR_NAME_RETRIES       4
#define OPERATOR_NAME_TRIES_KEY     "mtk-ccci-operator-name-tries"

static gboolean
operator_name_is_numeric (const gchar *name)
{
    if (!name || !*name)
        return FALSE;
    for (; *name; name++)
        if (!g_ascii_isdigit (*name))
            return FALSE;
    return TRUE;
}

static gboolean
operator_name_retry_cb (gpointer user_data)
{
    MMIfaceModem3gpp *self = MM_IFACE_MODEM_3GPP (user_data);

    mm_obj_dbg (self, "operator name was numeric: reloading registration info");
    mm_iface_modem_3gpp_reload_current_registration_info (self, NULL, NULL);
    g_object_unref (self);
    return G_SOURCE_REMOVE;
}

static gchar *
modem_3gpp_load_operator_name_finish (MMIfaceModem3gpp  *self,
                                      GAsyncResult      *res,
                                      GError           **error)
{
    gchar *name;
    guint  tries;

    name = g_task_propagate_pointer (G_TASK (res), error);
    tries = GPOINTER_TO_UINT (g_object_get_data (G_OBJECT (self), OPERATOR_NAME_TRIES_KEY));
    if (operator_name_is_numeric (name) && tries < OPERATOR_NAME_RETRIES) {
        g_object_set_data (G_OBJECT (self), OPERATOR_NAME_TRIES_KEY, GUINT_TO_POINTER (tries + 1));
        g_timeout_add_seconds (OPERATOR_NAME_RETRY_SECONDS, operator_name_retry_cb, g_object_ref (self));
    } else if (name && !operator_name_is_numeric (name)) {
        g_object_set_data (G_OBJECT (self), OPERATOR_NAME_TRIES_KEY, NULL);
    }
    return name;
}

static void
parent_load_operator_name_ready (MMIfaceModem3gpp *self,
                                 GAsyncResult     *res,
                                 GTask            *task)
{
    GError *error = NULL;
    gchar  *name;

    name = iface_modem_3gpp_parent->load_operator_name_finish (self, res, &error);
    if (error)
        g_task_return_error (task, error);
    else
        g_task_return_pointer (task, name, g_free);
    g_object_unref (task);
}

static void
modem_3gpp_load_operator_name (MMIfaceModem3gpp    *self,
                               GAsyncReadyCallback  callback,
                               gpointer             user_data)
{
    iface_modem_3gpp_parent->load_operator_name (
        self,
        (GAsyncReadyCallback)parent_load_operator_name_ready,
        g_task_new (self, NULL, callback, user_data));
}

/*****************************************************************************/
/* Profile format (3GPP profile manager interface)
 *
 * Context 0 is the PDN of the LTE attach: activating it only works when
 * the attach set it up, so never pick it for a new connection. The bearer
 * falls back to it when the network refuses a second context to the same
 * APN. */

static gboolean
profile_manager_check_format_finish (MMIfaceModem3gppProfileManager  *self,
                                     GAsyncResult                    *res,
                                     gboolean                        *new_id,
                                     gint                            *min_profile_id,
                                     gint                            *max_profile_id,
                                     GEqualFunc                      *apn_cmp,
                                     MM3gppProfileCmpFlags           *profile_cmp_flags,
                                     GError                         **error)
{
    if (!iface_modem_3gpp_profile_manager_parent->check_format_finish (self, res, new_id,
                                                                      min_profile_id, max_profile_id,
                                                                      apn_cmp, profile_cmp_flags,
                                                                      error))
        return FALSE;
    if (min_profile_id && *min_profile_id < 1)
        *min_profile_id = 1;
    return TRUE;
}

/*****************************************************************************/
/* Store profile (3GPP profile manager interface)
 *
 * begonia (MT6785, MOLY.LR13): right after AT+CGDCONT=<cid>,... the modem
 * answers AT+CGDCONT? with an empty list; a second later the context is
 * there. ModemManager reads the profile back at once to validate the update
 * ("Profile '1' not found"), so let the modem settle before reporting the
 * store as done. */

#define STORE_PROFILE_SETTLE_MS 1500

typedef struct {
    gint            profile_id;
    MMBearerApnType apn_type;
} StoreProfileResult;

static gboolean
profile_manager_store_profile_finish (MMIfaceModem3gppProfileManager  *self,
                                      GAsyncResult                    *res,
                                      gint                            *out_profile_id,
                                      MMBearerApnType                 *out_apn_type,
                                      GError                         **error)
{
    StoreProfileResult *r;

    if (!g_task_propagate_boolean (G_TASK (res), error))
        return FALSE;
    r = g_task_get_task_data (G_TASK (res));
    if (out_profile_id)
        *out_profile_id = r->profile_id;
    if (out_apn_type)
        *out_apn_type = r->apn_type;
    return TRUE;
}

static gboolean
store_profile_settled (GTask *task)
{
    g_task_return_boolean (task, TRUE);
    g_object_unref (task);
    return G_SOURCE_REMOVE;
}

static void
parent_store_profile_ready (MMIfaceModem3gppProfileManager *self,
                            GAsyncResult                   *res,
                            GTask                          *task)
{
    StoreProfileResult *r;
    GError             *error = NULL;

    r = g_task_get_task_data (task);
    if (!iface_modem_3gpp_profile_manager_parent->store_profile_finish (self, res,
                                                                       &r->profile_id,
                                                                       &r->apn_type,
                                                                       &error)) {
        g_task_return_error (task, error);
        g_object_unref (task);
        return;
    }
    g_timeout_add (STORE_PROFILE_SETTLE_MS, (GSourceFunc) store_profile_settled, task);
}

static void
profile_manager_store_profile (MMIfaceModem3gppProfileManager *self,
                               MM3gppProfile                  *profile,
                               const gchar                    *index_field,
                               GAsyncReadyCallback             callback,
                               gpointer                        user_data)
{
    GTask *task;

    task = g_task_new (self, NULL, callback, user_data);
    g_task_set_task_data (task, g_new0 (StoreProfileResult, 1), g_free);
    iface_modem_3gpp_profile_manager_parent->store_profile (
        self, profile, index_field,
        (GAsyncReadyCallback) parent_store_profile_ready,
        task);
}

/*****************************************************************************/
/* Allowed/preferred modes (Modem interface)
 *
 * The generic code has no way to set the modes of this modem ("Setting
 * allowed modes not supported"), so the network mode could not be chosen in
 * the settings. MediaTek's AT+ERAT=<rat>,<preferred> does it, as in the
 * mtk-legacy plugin of ModemManager: rat 0 2G, 1 3G, 2 2G+3G, 3 4G, 4 2G+4G,
 * 5 3G+4G, 6 2G+3G+4G; preferred 0 none, 2 3G. "+ERAT?" answers
 * "+ERAT: <current rat>,<gprs>,<rat>,<preferred>".
 * The modes with 4G are offered as "4G preferred": the settings ask for
 * exactly that, and with LTE allowed the modem itself camps on LTE first.
 * The stock MediaTek RIL sends these with preferred 0 too (ERAT=6,0 for
 * Android's LTE_GSM_WCDMA, 5,0 for LTE_WCDMA), so the same is sent here;
 * a request without a preference is accepted for them as well. */

static const struct {
    MMModemMode allowed;
    MMModemMode preferred;
    gint        rat;
    gint        pref;
} erat_modes[] = {
    { MM_MODEM_MODE_2G,                                       MM_MODEM_MODE_NONE, 0, 0 },
    { MM_MODEM_MODE_3G,                                       MM_MODEM_MODE_NONE, 1, 0 },
    { MM_MODEM_MODE_2G | MM_MODEM_MODE_3G,                    MM_MODEM_MODE_NONE, 2, 0 },
    { MM_MODEM_MODE_2G | MM_MODEM_MODE_3G,                    MM_MODEM_MODE_3G,   2, 2 },
    { MM_MODEM_MODE_4G,                                       MM_MODEM_MODE_NONE, 3, 0 },
    { MM_MODEM_MODE_3G | MM_MODEM_MODE_4G,                    MM_MODEM_MODE_4G,   5, 0 },
    { MM_MODEM_MODE_2G | MM_MODEM_MODE_3G | MM_MODEM_MODE_4G, MM_MODEM_MODE_4G,   6, 0 },
};

static GArray *
modem_load_supported_modes_finish (MMIfaceModem  *self,
                                   GAsyncResult  *res,
                                   GError       **error)
{
    return g_task_propagate_pointer (G_TASK (res), error);
}

static void
modem_load_supported_modes (MMIfaceModem        *self,
                            GAsyncReadyCallback  callback,
                            gpointer             user_data)
{
    GTask  *task;
    GArray *combinations;
    guint   i;

    task = g_task_new (self, NULL, callback, user_data);
    combinations = g_array_sized_new (FALSE, FALSE, sizeof (MMModemModeCombination),
                                      G_N_ELEMENTS (erat_modes));
    for (i = 0; i < G_N_ELEMENTS (erat_modes); i++) {
        MMModemModeCombination mode;

        mode.allowed = erat_modes[i].allowed;
        mode.preferred = erat_modes[i].preferred;
        g_array_append_val (combinations, mode);
    }
    g_task_return_pointer (task, combinations, (GDestroyNotify) g_array_unref);
    g_object_unref (task);
}

static gboolean
modem_load_current_modes_finish (MMIfaceModem  *self,
                                 GAsyncResult  *res,
                                 MMModemMode   *allowed,
                                 MMModemMode   *preferred,
                                 GError       **error)
{
    const gchar *response;
    gint         cur, gprs, rat, pref;
    guint        i;

    response = mm_base_modem_at_command_finish (MM_BASE_MODEM (self), res, error);
    if (!response)
        return FALSE;

    response = mm_strip_tag (response, "+ERAT:");
    if (sscanf (response, "%d,%d,%d,%d", &cur, &gprs, &rat, &pref) != 4) {
        g_set_error (error, MM_CORE_ERROR, MM_CORE_ERROR_FAILED,
                     "Couldn't parse +ERAT response: '%s'", response);
        return FALSE;
    }

    for (i = 0; i < G_N_ELEMENTS (erat_modes); i++) {
        if (erat_modes[i].rat == rat && erat_modes[i].pref == pref) {
            *allowed = erat_modes[i].allowed;
            *preferred = erat_modes[i].preferred;
            return TRUE;
        }
    }
    /* a preference we do not offer (e.g. set by hand): report the RAT alone */
    for (i = 0; i < G_N_ELEMENTS (erat_modes); i++) {
        if (erat_modes[i].rat == rat) {
            *allowed = erat_modes[i].allowed;
            *preferred = MM_MODEM_MODE_NONE;
            return TRUE;
        }
    }
    g_set_error (error, MM_CORE_ERROR, MM_CORE_ERROR_FAILED,
                 "Unknown +ERAT mode %d,%d", rat, pref);
    return FALSE;
}

static void
modem_load_current_modes (MMIfaceModem        *self,
                          GAsyncReadyCallback  callback,
                          gpointer             user_data)
{
    mm_base_modem_at_command (MM_BASE_MODEM (self), "+ERAT?", 3, FALSE, callback, user_data);
}

static gboolean
modem_set_current_modes_finish (MMIfaceModem  *self,
                                GAsyncResult  *res,
                                GError       **error)
{
    return g_task_propagate_boolean (G_TASK (res), error);
}

/* The modem takes a new AT+ERAT at once but uses it only from the next
 * radio power-on: until then it stays where it is (16.12.2026: 2G-only set,
 * still on HSPA after 25 s; after CFUN=4/CFUN=1 at once on EDGE). So when
 * the radio is on it is cycled here. With the radio off (CFUN=4 at modem
 * start) nothing more is needed. */

static void
cfun_on_ready (MMBaseModem  *self,
               GAsyncResult *res,
               GTask        *task)
{
    GError *error = NULL;

    if (!mm_base_modem_at_command_finish (self, res, &error)) {
        if (!GPOINTER_TO_INT (g_task_get_task_data (task))) {
            /* never leave the radio off: one more try */
            mm_obj_warn (self, "radio power on after the mode change failed (%s), retrying",
                         error->message);
            g_error_free (error);
            g_task_set_task_data (task, GINT_TO_POINTER (1), NULL);
            mm_base_modem_at_command (self, "+CFUN=1", 30, FALSE,
                                      (GAsyncReadyCallback) cfun_on_ready, task);
            return;
        }
        g_task_return_error (task, error);
    } else
        g_task_return_boolean (task, TRUE);
    g_object_unref (task);
}

static void
cfun_off_ready (MMBaseModem  *self,
                GAsyncResult *res,
                GTask        *task)
{
    GError *error = NULL;

    if (!mm_base_modem_at_command_finish (self, res, &error)) {
        mm_obj_warn (self, "radio power off for the mode change failed: %s", error->message);
        g_error_free (error);
    }
    mm_base_modem_at_command (self, "+CFUN=1", 30, FALSE,
                              (GAsyncReadyCallback) cfun_on_ready, task);
}

static void
cfun_query_ready (MMBaseModem  *self,
                  GAsyncResult *res,
                  GTask        *task)
{
    const gchar *response;

    response = mm_base_modem_at_command_finish (self, res, NULL);
    if (!response || !strstr (response, "+CFUN: 1")) {
        g_task_return_boolean (task, TRUE);
        g_object_unref (task);
        return;
    }
    mm_obj_msg (self, "network mode changed: restarting the radio to apply it");
    mm_base_modem_at_command (self, "+CFUN=4", 15, FALSE,
                              (GAsyncReadyCallback) cfun_off_ready, task);
}

static void
erat_set_ready (MMBaseModem  *self,
                GAsyncResult *res,
                GTask        *task)
{
    GError *error = NULL;

    if (!mm_base_modem_at_command_finish (self, res, &error)) {
        g_task_return_error (task, error);
        g_object_unref (task);
        return;
    }
    mm_base_modem_at_command (self, "+CFUN?", 5, FALSE,
                              (GAsyncReadyCallback) cfun_query_ready, task);
}

static void
modem_set_current_modes (MMIfaceModem        *self,
                         MMModemMode          allowed,
                         MMModemMode          preferred,
                         GAsyncReadyCallback  callback,
                         gpointer             user_data)
{
    GTask            *task;
    g_autofree gchar *command = NULL;
    guint             i;

    task = g_task_new (self, NULL, callback, user_data);

    /* "any" from the API: everything the modem has */
    if (allowed == MM_MODEM_MODE_ANY && preferred == MM_MODEM_MODE_NONE)
        allowed = MM_MODEM_MODE_2G | MM_MODEM_MODE_3G | MM_MODEM_MODE_4G;

    for (i = 0; i < G_N_ELEMENTS (erat_modes); i++) {
        if (erat_modes[i].allowed == allowed &&
            (erat_modes[i].preferred == preferred ||
             (preferred == MM_MODEM_MODE_NONE && erat_modes[i].preferred == MM_MODEM_MODE_4G)))
            break;
    }
    if (i == G_N_ELEMENTS (erat_modes)) {
        g_autofree gchar *allowed_str = mm_modem_mode_build_string_from_mask (allowed);
        g_autofree gchar *preferred_str = mm_modem_mode_build_string_from_mask (preferred);

        g_task_return_new_error (task, MM_CORE_ERROR, MM_CORE_ERROR_UNSUPPORTED,
                                 "Requested mode (allowed: '%s', preferred: '%s') not supported",
                                 allowed_str, preferred_str);
        g_object_unref (task);
        return;
    }

    command = g_strdup_printf ("+ERAT=%d,%d", erat_modes[i].rat, erat_modes[i].pref);
    mm_base_modem_at_command (MM_BASE_MODEM (self), command, 30, FALSE,
                              (GAsyncReadyCallback) erat_set_ready, task);
}

/*****************************************************************************/
/* Radio off (Modem interface): the generic modem has no power down, and
 * ModemManager needs one around a change of the initial EPS bearer. */

static gboolean
modem_power_down_finish (MMIfaceModem  *self,
                         GAsyncResult  *res,
                         GError       **error)
{
    return !!mm_base_modem_at_command_finish (MM_BASE_MODEM (self), res, error);
}

static void
modem_power_down (MMIfaceModem        *self,
                  GAsyncReadyCallback  callback,
                  gpointer             user_data)
{
    mm_base_modem_at_command (MM_BASE_MODEM (self), "+CFUN=4", 15, FALSE, callback, user_data);
}

/*****************************************************************************/
/* Initial EPS bearer (3GPP interface)
 *
 * The MT6785 modem (MOLY LR13) attaches to LTE with the APN of PDP context
 * 1; the MTK RIL also sends it as AT+EIAAPN. With context 1 empty the
 * attach never completes: the modem stays "searching" on every LTE network
 * and does not fall back to 3G either (23.12.2026, roaming SIM; with
 * context 1 = the operator APN: LTE registration at once). */

static MMBearerProperties *
initial_eps_finish (MMIfaceModem3gpp  *self,
                    GAsyncResult      *res,
                    GError           **error)
{
    return g_task_propagate_pointer (G_TASK (res), error);
}

static void
initial_eps_cgdcont_ready (MMBaseModem  *self,
                           GAsyncResult *res,
                           GTask        *task)
{
    const gchar        *response;
    GError             *error = NULL;
    GList              *list, *l;
    MMBearerProperties *props;

    response = mm_base_modem_at_command_finish (self, res, &error);
    if (!response) {
        g_task_return_error (task, error);
        g_object_unref (task);
        return;
    }
    list = mm_3gpp_parse_cgdcont_read_response (response, NULL);
    props = mm_bearer_properties_new ();
    for (l = list; l; l = l->next) {
        MM3gppPdpContext *pdp = l->data;

        if (pdp->cid != 1)
            continue;
        mm_bearer_properties_set_apn (props, pdp->apn ? pdp->apn : "");
        mm_bearer_properties_set_ip_type (props, pdp->pdp_type);
        break;
    }
    mm_3gpp_pdp_context_list_free (list);
    g_task_return_pointer (task, props, g_object_unref);
    g_object_unref (task);
}

static void
load_initial_eps (MMIfaceModem3gpp    *self,
                  GAsyncReadyCallback  callback,
                  gpointer             user_data)
{
    mm_base_modem_at_command (MM_BASE_MODEM (self), "+CGDCONT?", 5, FALSE,
                              (GAsyncReadyCallback) initial_eps_cgdcont_ready,
                              g_task_new (self, NULL, callback, user_data));
}

static gboolean
set_initial_eps_finish (MMIfaceModem3gpp  *self,
                        GAsyncResult      *res,
                        GError           **error)
{
    return g_task_propagate_boolean (G_TASK (res), error);
}

static void
set_initial_eps_eiaapn_ready (MMBaseModem  *self,
                              GAsyncResult *res,
                              GTask        *task)
{
    g_autoptr(GError) error = NULL;

    /* informative only: context 1 is what the attach uses */
    if (!mm_base_modem_at_command_finish (self, res, &error))
        mm_obj_warn (self, "AT+EIAAPN failed: %s", error->message);
    g_task_return_boolean (task, TRUE);
    g_object_unref (task);
}

static void
set_initial_eps_cgdcont_ready (MMBaseModem  *self,
                               GAsyncResult *res,
                               GTask        *task)
{
    GError           *error = NULL;
    g_autofree gchar *cmd = NULL;
    g_autofree gchar *quoted = NULL;

    if (!mm_base_modem_at_command_finish (self, res, &error)) {
        g_task_return_error (task, error);
        g_object_unref (task);
        return;
    }
    quoted = mm_at_quote_string (g_task_get_task_data (task));
    cmd = g_strdup_printf ("+EIAAPN=%s,0", quoted);
    mm_base_modem_at_command (self, cmd, 5, FALSE,
                              (GAsyncReadyCallback) set_initial_eps_eiaapn_ready, task);
}

static void
set_initial_eps (MMIfaceModem3gpp    *self,
                 MMBearerProperties  *props,
                 GAsyncReadyCallback  callback,
                 gpointer             user_data)
{
    GTask            *task;
    const gchar      *apn = mm_bearer_properties_get_apn (props);
    MMBearerIpFamily  family = mm_bearer_properties_get_ip_type (props);
    g_autofree gchar *cmd = NULL;
    g_autofree gchar *quoted = NULL;

    task = g_task_new (self, NULL, callback, user_data);
    if (!apn)
        apn = "";
    g_task_set_task_data (task, g_strdup (apn), g_free);
    if (family == MM_BEARER_IP_FAMILY_NONE || family == MM_BEARER_IP_FAMILY_ANY)
        family = MM_BEARER_IP_FAMILY_IPV4V6;
    quoted = mm_at_quote_string (apn);
    cmd = g_strdup_printf ("+CGDCONT=1,\"%s\",%s",
                           mm_3gpp_get_pdp_type_from_ip_family (family), quoted);
    mm_base_modem_at_command (MM_BASE_MODEM (self), cmd, 5, FALSE,
                              (GAsyncReadyCallback) set_initial_eps_cgdcont_ready, task);
}

/*****************************************************************************/
/* Create bearer (Modem interface) */

static MMBaseBearer *
modem_create_bearer_finish (MMIfaceModem  *self,
                            GAsyncResult  *res,
                            GError       **error)
{
    return g_task_propagate_pointer (G_TASK (res), error);
}

static void
bearer_new_ready (GObject      *source,
                  GAsyncResult *res,
                  GTask        *task)
{
    MMBaseBearer *bearer;
    GError       *error = NULL;

    bearer = mm_broadband_bearer_mtk_ccci_new_finish (res, &error);
    if (!bearer)
        g_task_return_error (task, error);
    else
        g_task_return_pointer (task, bearer, g_object_unref);
    g_object_unref (task);
}

static void
modem_create_bearer (MMIfaceModem        *self,
                     MMBearerProperties  *props,
                     GAsyncReadyCallback  callback,
                     gpointer             user_data)
{
    mm_obj_dbg (self, "creating MTK CCCI bearer...");
    mm_broadband_bearer_mtk_ccci_new (MM_BROADBAND_MODEM (self),
                                      props,
                                      NULL, /* cancellable */
                                      (GAsyncReadyCallback) bearer_new_ready,
                                      g_task_new (self, NULL, callback, user_data));
}

/*****************************************************************************/
/* Check support (Voice interface)
 *
 * The modem answers the "AT+CLCC=?" probe of the generic code with
 * +CME ERROR: 100 although +CLCC works. Without +CLCC the generic code
 * drops calls that do not keep sending RING (and this modem never does,
 * see mm-mtk-ccci-mipc.c) after 10 s and does not follow the call state, so
 * probe the plain command instead. */

static gboolean
modem_voice_check_support_finish (MMIfaceModemVoice  *self,
                                  GAsyncResult       *res,
                                  GError            **error)
{
    return g_task_propagate_boolean (G_TASK (res), error);
}

static void
clcc_check_ready (MMBaseModem  *self,
                  GAsyncResult *res,
                  GTask        *task)
{
    MMBroadbandModemMtkCcci *modem = MM_BROADBAND_MODEM_MTK_CCCI (self);
    g_autoptr(GError)        error = NULL;

    /* while the SIM is still locked, +CLCC fails with a SIM error */
    modem->clcc_supported = !!mm_base_modem_at_command_finish (self, res, &error) ||
        g_error_matches (error, MM_MOBILE_EQUIPMENT_ERROR, MM_MOBILE_EQUIPMENT_ERROR_SIM_PIN) ||
        g_error_matches (error, MM_MOBILE_EQUIPMENT_ERROR, MM_MOBILE_EQUIPMENT_ERROR_SIM_PUK) ||
        g_error_matches (error, MM_MOBILE_EQUIPMENT_ERROR, MM_MOBILE_EQUIPMENT_ERROR_SIM_BUSY);
    mm_obj_dbg (self, "+CLCC %ssupported", modem->clcc_supported ? "" : "not ");
    g_object_set (self,
                  MM_IFACE_MODEM_VOICE_PERIODIC_CALL_LIST_CHECK_DISABLED, !modem->clcc_supported,
                  NULL);
    g_task_return_boolean (task, TRUE);
    g_object_unref (task);
}

static void
parent_voice_check_support_ready (MMIfaceModemVoice *self,
                                  GAsyncResult      *res,
                                  GTask             *task)
{
    GError *error = NULL;

    if (!iface_modem_voice_parent->check_support_finish (self, res, &error)) {
        g_task_return_error (task, error);
        g_object_unref (task);
        return;
    }
    mm_base_modem_at_command (MM_BASE_MODEM (self),
                              "+CLCC",
                              5,
                              FALSE,
                              (GAsyncReadyCallback) clcc_check_ready,
                              task);
}

static void
modem_voice_check_support (MMIfaceModemVoice   *self,
                           GAsyncReadyCallback  callback,
                           gpointer             user_data)
{
    iface_modem_voice_parent->check_support (
        self,
        (GAsyncReadyCallback) parent_voice_check_support_ready,
        g_task_new (self, NULL, callback, user_data));
}

/*****************************************************************************/
/* Load call list (Voice interface)
 *
 * The modem lists international numbers without the leading '+' and only
 * says so with <type> 145 (as 3GPP TS 27.007 allows), which the generic
 * parser ignores: the number in the call log then cannot be dialled back.
 * Add the '+' for those. */

#define TOA_INTERNATIONAL 145

static gboolean
modem_voice_load_call_list_finish (MMIfaceModemVoice  *self,
                                   GAsyncResult       *res,
                                   GList             **out_call_info_list,
                                   GError            **error)
{
    GError *inner_error = NULL;
    GList  *list;

    list = g_task_propagate_pointer (G_TASK (res), &inner_error);
    if (inner_error) {
        g_propagate_error (error, inner_error);
        return FALSE;
    }
    *out_call_info_list = list;
    return TRUE;
}

static void
add_international_prefix (const gchar *response,
                          GList       *list)
{
    g_autoptr(GRegex)     r = NULL;
    g_autoptr(GMatchInfo) match_info = NULL;

    r = g_regex_new ("\\+CLCC:\\s*(\\d+),[^,]*,[^,]*,[^,]*,[^,]*,\\s*\"([^\"]*)\",\\s*(\\d+)",
                     G_REGEX_RAW, 0, NULL);
    g_assert (r);
    g_regex_match (r, response, 0, &match_info);
    for (; g_match_info_matches (match_info); g_match_info_next (match_info, NULL)) {
        guint  idx = 0, type = 0;
        GList *l;

        if (!mm_get_uint_from_match_info (match_info, 1, &idx) ||
            !mm_get_uint_from_match_info (match_info, 3, &type) ||
            type != TOA_INTERNATIONAL)
            continue;
        for (l = list; l; l = g_list_next (l)) {
            MMCallInfo *info = l->data;
            gchar      *number;

            if (info->index != idx || !info->number || !info->number[0] || info->number[0] == '+')
                continue;
            number = g_strconcat ("+", info->number, NULL);
            g_free (info->number);
            info->number = number;
        }
    }
}

static void
clcc_ready (MMBaseModem  *self,
            GAsyncResult *res,
            GTask        *task)
{
    const gchar *response;
    GError      *error = NULL;
    GList       *list = NULL;

    response = mm_base_modem_at_command_finish (self, res, &error);
    if (!response || !mm_3gpp_parse_clcc_response (response, self, &list, &error)) {
        g_task_return_error (task, error);
    } else {
        add_international_prefix (response, list);
        g_task_return_pointer (task, list, (GDestroyNotify) mm_3gpp_call_info_list_free);
    }
    g_object_unref (task);
}

static void
modem_voice_load_call_list (MMIfaceModemVoice   *self,
                            GAsyncReadyCallback  callback,
                            gpointer             user_data)
{
    mm_base_modem_at_command (MM_BASE_MODEM (self),
                              "+CLCC",
                              5,
                              FALSE,
                              (GAsyncReadyCallback) clcc_ready,
                              g_task_new (self, NULL, callback, user_data));
}

/*****************************************************************************/
/* Create call (Voice interface) */

static MMBaseCall *
modem_voice_create_call (MMIfaceModemVoice *self,
                         MMCallDirection    direction,
                         const gchar       *number,
                         const guint        dtmf_tone_duration)
{
    gboolean clcc = MM_BROADBAND_MODEM_MTK_CCCI (self)->clcc_supported;

    /* as the generic code does when its +CLCC probe succeeds */
    return mm_call_at_new (MM_BASE_MODEM (self),
                           G_OBJECT (self),
                           direction,
                           number,
                           dtmf_tone_duration,
                           clcc,  /* skip incoming timeout */
                           clcc,  /* dialing->ringing supported */
                           clcc); /* ringing->active supported */
}

/*****************************************************************************/
/* Setup/cleanup unsolicited events (Voice interface)
 *
 * Besides the generic AT handlers, approve incoming calls over MIPC: the
 * modem does not ring before that. */

static gboolean
modem_voice_unsolicited_events_finish (MMIfaceModemVoice  *self,
                                       GAsyncResult       *res,
                                       GError            **error)
{
    return g_task_propagate_boolean (G_TASK (res), error);
}

static void
parent_setup_unsolicited_events_ready (MMIfaceModemVoice *self,
                                       GAsyncResult      *res,
                                       GTask             *task)
{
    MMBroadbandModemMtkCcci *modem = MM_BROADBAND_MODEM_MTK_CCCI (self);
    GError                  *error = NULL;

    if (!iface_modem_voice_parent->setup_unsolicited_events_finish (self, res, &error)) {
        g_task_return_error (task, error);
        g_object_unref (task);
        return;
    }

    if (!modem->mipc) {
        modem->mipc = mm_mtk_ccci_mipc_new (self, MIPC_CALL_PORT, &error);
        if (!modem->mipc) {
            /* calls still work outgoing; incoming ones never ring */
            mm_obj_warn (self, "cannot approve incoming calls: %s", error->message);
            g_clear_error (&error);
        }
    }
    g_task_return_boolean (task, TRUE);
    g_object_unref (task);
}

static void
modem_voice_setup_unsolicited_events (MMIfaceModemVoice   *self,
                                      GAsyncReadyCallback  callback,
                                      gpointer             user_data)
{
    iface_modem_voice_parent->setup_unsolicited_events (
        self,
        (GAsyncReadyCallback) parent_setup_unsolicited_events_ready,
        g_task_new (self, NULL, callback, user_data));
}

static void
parent_cleanup_unsolicited_events_ready (MMIfaceModemVoice *self,
                                         GAsyncResult      *res,
                                         GTask             *task)
{
    GError *error = NULL;

    if (!iface_modem_voice_parent->cleanup_unsolicited_events_finish (self, res, &error))
        g_task_return_error (task, error);
    else
        g_task_return_boolean (task, TRUE);
    g_object_unref (task);
}

static void
modem_voice_cleanup_unsolicited_events (MMIfaceModemVoice   *self,
                                        GAsyncReadyCallback  callback,
                                        gpointer             user_data)
{
    MMBroadbandModemMtkCcci *modem = MM_BROADBAND_MODEM_MTK_CCCI (self);

    g_clear_pointer (&modem->mipc, mm_mtk_ccci_mipc_free);
    iface_modem_voice_parent->cleanup_unsolicited_events (
        self,
        (GAsyncReadyCallback) parent_cleanup_unsolicited_events_ready,
        g_task_new (self, NULL, callback, user_data));
}

/*****************************************************************************/
/* Ports */

static void
setup_ports (MMBroadbandModem *self)
{
    g_autoptr(GRegex)  eif = NULL;
    MMPortSerialAt    *primary;

    MM_BROADBAND_MODEM_CLASS (mm_broadband_modem_mtk_ccci_parent_class)->setup_ports (self);

    /* +EIF reports outside of a connection attempt: swallow them. A bearer
     * installs its own handler for the same pattern while it lives. */
    primary = mm_base_modem_peek_port_primary (MM_BASE_MODEM (self));
    if (!primary)
        return;
    eif = g_regex_new ("\\r\\n\\+EIF:\\s*(\\d+),\\s*([a-z]+)([^\\r\\n]*)\\r\\n",
                       G_REGEX_RAW | G_REGEX_OPTIMIZE, 0, NULL);
    mm_port_serial_at_add_unsolicited_msg_handler (primary, eif, NULL, NULL, NULL);
}

/*****************************************************************************/

MMBroadbandModemMtkCcci *
mm_broadband_modem_mtk_ccci_new (const gchar  *device,
                                 const gchar  *physdev,
                                 const gchar **drivers,
                                 const gchar  *plugin,
                                 guint16       vendor_id,
                                 guint16       product_id)
{
    return g_object_new (MM_TYPE_BROADBAND_MODEM_MTK_CCCI,
                         MM_BASE_MODEM_DEVICE, device,
                         MM_BASE_MODEM_PHYSDEV, physdev,
                         MM_BASE_MODEM_DRIVERS, drivers,
                         MM_BASE_MODEM_PLUGIN, plugin,
                         MM_BASE_MODEM_VENDOR_ID, vendor_id,
                         MM_BASE_MODEM_PRODUCT_ID, product_id,
                         /* data only over the ccmni net ports */
                         MM_BASE_MODEM_DATA_NET_SUPPORTED, TRUE,
                         MM_BASE_MODEM_DATA_TTY_SUPPORTED, FALSE,
                         NULL);
}

static void
mm_broadband_modem_mtk_ccci_init (MMBroadbandModemMtkCcci *self)
{
}

static void
finalize (GObject *object)
{
    MMBroadbandModemMtkCcci *self = MM_BROADBAND_MODEM_MTK_CCCI (object);

    g_clear_pointer (&self->mipc, mm_mtk_ccci_mipc_free);
    G_OBJECT_CLASS (mm_broadband_modem_mtk_ccci_parent_class)->finalize (object);
}

static void
iface_modem_init (MMIfaceModemInterface *iface)
{
    iface->create_bearer = modem_create_bearer;
    iface->create_bearer_finish = modem_create_bearer_finish;
    iface->load_supported_modes = modem_load_supported_modes;
    iface->load_supported_modes_finish = modem_load_supported_modes_finish;
    iface->load_current_modes = modem_load_current_modes;
    iface->load_current_modes_finish = modem_load_current_modes_finish;
    iface->set_current_modes = modem_set_current_modes;
    iface->modem_power_down = modem_power_down;
    iface->modem_power_down_finish = modem_power_down_finish;
    iface->set_current_modes_finish = modem_set_current_modes_finish;
}

static void
iface_modem_3gpp_init (MMIfaceModem3gppInterface *iface)
{
    iface_modem_3gpp_parent = g_type_interface_peek_parent (iface);

    iface->load_operator_name = modem_3gpp_load_operator_name;
    iface->load_operator_name_finish = modem_3gpp_load_operator_name_finish;
    iface->load_initial_eps_bearer = load_initial_eps;
    iface->load_initial_eps_bearer_finish = initial_eps_finish;
    iface->load_initial_eps_bearer_settings = load_initial_eps;
    iface->load_initial_eps_bearer_settings_finish = initial_eps_finish;
    iface->set_initial_eps_bearer_settings = set_initial_eps;
    iface->set_initial_eps_bearer_settings_finish = set_initial_eps_finish;
}

static void
iface_modem_3gpp_profile_manager_init (MMIfaceModem3gppProfileManagerInterface *iface)
{
    iface_modem_3gpp_profile_manager_parent = g_type_interface_peek_parent (iface);

    iface->check_format = iface_modem_3gpp_profile_manager_parent->check_format;
    iface->check_format_finish = profile_manager_check_format_finish;
    iface->store_profile = profile_manager_store_profile;
    iface->store_profile_finish = profile_manager_store_profile_finish;
}

static void
iface_modem_3gpp_ussd_init (MMIfaceModem3gppUssdInterface *iface)
{
    iface_modem_3gpp_ussd_parent = g_type_interface_peek_parent (iface);

    iface->encode = modem_3gpp_ussd_encode;
}

static void
iface_modem_voice_init (MMIfaceModemVoiceInterface *iface)
{
    iface_modem_voice_parent = g_type_interface_peek_parent (iface);

    iface->check_support = modem_voice_check_support;
    iface->check_support_finish = modem_voice_check_support_finish;
    iface->create_call = modem_voice_create_call;
    iface->load_call_list = modem_voice_load_call_list;
    iface->load_call_list_finish = modem_voice_load_call_list_finish;
    iface->setup_unsolicited_events = modem_voice_setup_unsolicited_events;
    iface->setup_unsolicited_events_finish = modem_voice_unsolicited_events_finish;
    iface->cleanup_unsolicited_events = modem_voice_cleanup_unsolicited_events;
    iface->cleanup_unsolicited_events_finish = modem_voice_unsolicited_events_finish;
}

static void
mm_broadband_modem_mtk_ccci_class_init (MMBroadbandModemMtkCcciClass *klass)
{
    GObjectClass          *object_class = G_OBJECT_CLASS (klass);
    MMBroadbandModemClass *broadband_modem_class = MM_BROADBAND_MODEM_CLASS (klass);

    object_class->finalize = finalize;
    broadband_modem_class->setup_ports = setup_ports;
}
