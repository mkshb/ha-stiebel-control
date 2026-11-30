/*
 * Signal Request Table — WPL 09 ACS classic / WPM3 / FET
 *
 * Based on the existing WPL10AC polling set and local WPL9 adjustments.
 * CAN B / WPM3 display connection, 50 kbps, normal PC sender 0x680.
 * FET temperature/humidity (0x4ec7/0x4ec8, member 0x401) are received passively.
 * Live audit on 2026-10-29: 44/45 periodic reads valid; ABTAUUNGAKTIV (the 45th) is no longer
 * polled, see below.
 * See docs/WPL9.md for per-signal evidence and remaining limitations.
 *
 * See signal_requests_base.h for the base macro definition.
 */

#ifndef SIGNAL_REQUESTS_WPL9_H
#define SIGNAL_REQUESTS_WPL9_H

#include "config.h"
#include "signal_requests_base.h"

extern const SignalRequest signalRequests[] = {
    SIGNAL_REQUESTS_BASE   // date/time, EVU lock, operating mode, energy counters

    // ========================================================================
    // BOILER / KESSEL (0x180)
    // ========================================================================
    {"AUSSENTEMP",                 FREQ_30S,   cm_kessel},
    {"HILFSKESSELSOLL",            FREQ_30S,   cm_kessel},
    {"KESSELSOLLTEMP",             FREQ_30S,   cm_kessel},
    {"SPEICHERISTTEMP",            FREQ_30S,   cm_kessel},   // DHW actual temperature
    {"DRUCK_HEIZKREIS",            FREQ_30S,   cm_kessel},
    {"WPVORLAUFIST",               FREQ_30S,   cm_kessel},   // Keep existing KESSEL flow-temperature feedback updating.
    {"SPEICHERSOLLTEMP",           FREQ_10MIN, cm_kessel},   // Preserve the separate legacy KESSEL feedback; do not alias MANAGER.

    // Hydraulics and limits; real values on the KESSEL bus scan 2026-11-29.
    // Semantics follow the signal names, a display check is still open.
    {"VORLAUFISTTEMP_WP",              FREQ_1MIN,  cm_kessel},   // 0x4f41
    {"RUECKLAUFISTTEMP_WP",            FREQ_1MIN,  cm_kessel},   // 0x4f43
    {"VOLUMENSTROM_4F47",              FREQ_1MIN,  cm_kessel},   // 0x4f47 l/min
    {"HEIZKURVE",                      FREQ_60MIN, cm_kessel},   // 0x010e
    {"BIVALENTPARALLELTEMPERATUR_HZG", FREQ_60MIN, cm_kessel},   // 0x01ac
    {"BIVALENTPARALLELTEMPERATUR_WW",  FREQ_60MIN, cm_kessel},   // 0x01ad
    {"BIVALENZALTERNATIVTEMPERATUR_HZG", FREQ_60MIN, cm_kessel}, // 0x01ae
    {"BIVALENZALTERNATIVTEMPERATUR_WW",  FREQ_60MIN, cm_kessel}, // 0x01af
    {"MAX_HEIZUNG_TEMP",               FREQ_60MIN, cm_kessel},   // 0x01e8
    {"MAX_TEMP_KESSEL",                FREQ_60MIN, cm_kessel},   // 0x0028
    {"AUSSEN_FROSTTEMP",               FREQ_60MIN, cm_kessel},   // 0x0a00
    // Buffer: the heating curve sets PUFFERSOLL (same value as KESSELSOLLTEMP); the heat
    // pump charges the buffer until its lower sensor reaches it (KESSEL scan 2026-11-29:
    // PUFFERTRIEB 1, KOMBISPEICHER 1, setpoint 28.7, bottom 29.0, SAMMLER_PUMPE 256).
    {"PUFFERTEMP_UNTEN1",              FREQ_30S,   cm_kessel},   // 0x0078
    {"PUFFERSOLL",                     FREQ_1MIN,  cm_kessel},   // 0x01d5
    {"SAMMLER_PUMPE",                  FREQ_1MIN,  cm_kessel},   // 0x0064, raw bit field
    // Design point and DHW settings (KESSEL scan: -10 C / 8.2 kW, DHW anti-legionella
    // setpoint 60 C, hysteresis 3 K, anti-legionella treatment off).
    {"AUSLEGUNGSTEMPERATUR",           FREQ_60MIN, cm_kessel},   // 0x0665 C
    {"WAERMEBEDARF",                   FREQ_60MIN, cm_kessel},   // 0x0666 kW
    {"WW_SOLLTEMPERATUR",              FREQ_60MIN, cm_kessel},   // 0x4ef9 C
    {"WARMWASSERHYSTERESE",            FREQ_60MIN, cm_kessel},   // 0x4f25 K
    {"ANTILEGIONELLENBEHANDLUNG",      FREQ_10MIN, cm_kessel},   // 0x4f28, raw 0/1
    {"ANTILEGIONELLEN",                FREQ_10MIN, cm_manager},  // 0x0101

    // DHW settings: verified CAN-B feedback, matching writable discovery.
    {"EINSTELL_SPEICHERSOLLTEMP",  FREQ_10MIN, cm_kessel_canb},
    {"EINSTELL_SPEICHERSOLLTEMP2", FREQ_10MIN, cm_kessel_canb},

    // ========================================================================
    // HEATING MODULE (0x500)
    // ========================================================================
    // Not validated on WPL9: HEIZMODUL returned fresh -255 in repeated audits.
    // Keep this candidate for future source/register investigation.
    // {"VERDAMPFERTEMP",          FREQ_30S,   cm_heizmodul},
    // ABTAUUNGAKTIV (0x0061) is not polled: bus capture 2026-11-29/30 (810 reads, 15 defrosts)
    // answers 0x0200 whenever the compressor runs (heating, DHW and all defrosts) and 0x0000 at
    // standstill, never 0x0001. It does not show a defrost; "Abtauung läuft" comes from the
    // MANAGER status word 0x4e6a, "compressor active" from VERDICHTER.

    // MANAGER/WW_ECO is also not validated on WPL9 (fresh -255).
    // Its template-triggered read is disabled for this model in common.yaml.

    // ========================================================================
    // ROOM SETPOINTS — single member (MANAGER) to avoid duplicate/-255 entities
    // ========================================================================
    {"RAUMSOLLTEMP_I",             FREQ_30S,   cm_manager},
    {"RAUMSOLLTEMP_NACHT",         FREQ_30S,   cm_manager},
    {"SPEICHERSOLLTEMP",           FREQ_10MIN, cm_manager},
    {"KESSELSOLLTEMP",             FREQ_30S,   cm_manager},  // Existing MANAGER entity stopped changing after the profile update.
    // Circulation pump outputs and settings; real values on the MANAGER bus scan
    // 2026-11-29 (PWM 50 %, 2.0 V, standby 45 %, max 100 %, spread 4.0 K).
    // Whether PWM/voltage follow the live pump speed is still to be observed.
    {"LEISTUNG_PWM_X1_16",         FREQ_1MIN,  cm_manager},  // 0x071b %
    {"LEISTUNG_PWM_X1_17",         FREQ_1MIN,  cm_manager},  // 0x071f %
    {"LEISTUNG_VOLT_X1_17",        FREQ_1MIN,  cm_manager},  // 0x0720 V
    {"PUMPE_X1_16",                FREQ_1MIN,  cm_manager},  // 0x071a
    {"PUMPE_X1_17",                FREQ_1MIN,  cm_manager},  // 0x071e
    {"SOLLSPREIZUNG",              FREQ_60MIN, cm_manager},  // 0x067e K
    {"STANDBY_PUMPENLEISTUNG",     FREQ_60MIN, cm_manager},  // 0x067d %
    {"MAXIMALE_PUMPENLEISTUNG",    FREQ_60MIN, cm_manager},  // 0x067f %
    // Electric booster (NHZ/DHC): stage relays and 2nd heat generator status, to see
    // when it switches on and which runtime counter (DHC1, DHC2, DHC12) it feeds.
    {"RELAIS_NHZ1",                FREQ_1MIN,  cm_manager},  // 0xb3be
    {"RELAIS_NHZ2",                FREQ_1MIN,  cm_manager},  // 0xb3bf
    {"RELAIS_NHZ3",                FREQ_1MIN,  cm_manager},  // 0xb3c0
    {"ZWEITER_WE_STATUS",          FREQ_1MIN,  cm_manager},  // 0xfdab
    // The WPM's own heating efficiency (scan: day 3.50, year 3.48).
    {"HEIZEN_EFFIZIENZ_TAG",       FREQ_10MIN, cm_manager},  // 0x501d
    {"HEIZEN_EFFIZIENZ_JAHR",      FREQ_60MIN, cm_manager},  // 0x501e
    // Same for DHW (capture 2026-11-30: day 2.36, year 2.90).
    {"WARMWASSER_EFFIZIENZ_TAG",   FREQ_10MIN, cm_manager},  // 0x5021
    {"WARMWASSER_EFFIZIENZ_JAHR",  FREQ_60MIN, cm_manager},  // 0x5022
    // Restore the previously used MANAGER return-temperature source.
    // KESSEL returned fresh -255; valid MANAGER feedback was confirmed live.
    {"RUECKLAUFISTTEMP",           FREQ_30S,   cm_manager},

    // Matched to WPM display photos and targeted CAN reads, 2026-11-15.
    {"LAUFZEIT_VD_HEIZEN",           FREQ_10MIN, cm_heizmodul_wpl},
    {"LAUFZEIT_VD_WW",               FREQ_10MIN, cm_heizmodul_wpl},
    {"LZ_VERD_1_KUEHLBETRIEB",        FREQ_10MIN, cm_heizmodul_wpl},
    {"LAUFZEIT_VD_ABTAUEN",           FREQ_10MIN, cm_heizmodul_wpl},
    // Poll thousands; its reply requests the remainder immediately (fresh pair).
    {"VERDICHTER_STARTS_K_4EF0",      FREQ_1MIN, cm_heizmodul_wpl},

    // Refrigerant circuit, compressor and defrost; real values on the
    // HEIZMODUL_WPL bus scan 2026-11-29, scaling as on the WPL-A 07 (HA_WPL9_IWS_SCALING).
    {"HEISSGAS_TEMP",                   FREQ_1MIN,  cm_heizmodul_wpl},   // 0x0265
    {"ANZEIGE_HOCHDRUCK",               FREQ_1MIN,  cm_heizmodul_wpl},   // 0x07a6 bar
    {"ANZEIGE_NIEDERDRUCK",             FREQ_1MIN,  cm_heizmodul_wpl},   // 0x07a7 bar
    {"VERDAMPFERISTTEMP_KOMPENSIERT",   FREQ_1MIN,  cm_heizmodul_wpl},   // 0x07a9
    {"VERDICHTER_EINTRITTSTEMP",        FREQ_1MIN,  cm_heizmodul_wpl},   // 0x06d9
    {"ISTWERT_UEBERHITZUNG_VERDAMPFER", FREQ_1MIN,  cm_heizmodul_wpl},   // 0x07f4 K
    {"SOLLWERT_UEBERHITZUNG",           FREQ_10MIN, cm_heizmodul_wpl},   // 0x07f3 K
    {"ISTDREHZAHL_VERDICHTER",          FREQ_1MIN,  cm_heizmodul_wpl},   // 0x06eb, unit open
    {"LUEFTERDREHZAHL",                 FREQ_1MIN,  cm_heizmodul_wpl},   // 0x0833 %
    {"AUSSENTEMPERATUR_WP",             FREQ_10MIN, cm_heizmodul_wpl},   // 0x4f4f, air inlet
    {"TEMPERATUR_INV_VERDICHTER",       FREQ_10MIN, cm_heizmodul_wpl},   // 0xc1e7
    {"STARTS_ABTAUUNG",                 FREQ_10MIN, cm_heizmodul_wpl},   // 0x0806
    {"ZEITDAUER_LETZTE_ABTAUUNG",       FREQ_10MIN, cm_heizmodul_wpl},   // 0x0807 min
    {"LAUFZEIT_DHC1",                   FREQ_60MIN, cm_heizmodul_wpl},   // 0x0259 h
    {"LAUFZEIT_DHC2",                   FREQ_60MIN, cm_heizmodul_wpl},   // 0x025a h
    {"LZ_DHC12",                        FREQ_60MIN, cm_heizmodul_wpl},   // 0x0805 h
    // Inverter: live electrical power = voltage x current (scan: 218.7 V, 8.7 A).
    {"SPANNUNG_INVERTER",               FREQ_1MIN,  cm_heizmodul_wpl},   // 0x06b1 V
    {"STROM_INVERTER",                  FREQ_1MIN,  cm_heizmodul_wpl},   // 0x06b2 A
    {"STROM_MOTOR",                     FREQ_1MIN,  cm_heizmodul_wpl},   // 0x06b4 A
    {"SOLLDREHZAHL_VERDICHTER",         FREQ_1MIN,  cm_heizmodul_wpl},   // 0x06ec, unit open
    {"UMGEBUNGSTEMPERATUR_INVERTER",    FREQ_10MIN, cm_heizmodul_wpl},   // 0xc1e6 C

    // ========================================================================
    // ENERGY: WPM electricity and heat counters on 0x514 (see migration notes)
    // ========================================================================
    SIGNAL_REQUESTS_ENERGY_IWS   // daily and total energy counters (signal_requests_base.h)
    // NHZ totals also need their kWh remainder (the photographed totals are <1 MWh).
    {"WAERMEERTRAG_2WE_HEIZ_SUM_KWH", FREQ_10MIN, cm_heizmodul_wpl},
    {"WAERMEERTRAG_2WE_WW_SUM_KWH",   FREQ_10MIN, cm_heizmodul_wpl},
};

extern const size_t SIGNAL_REQUEST_COUNT_VALUE = sizeof(signalRequests) / sizeof(SignalRequest);

#endif // SIGNAL_REQUESTS_WPL9_H
