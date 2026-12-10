/*
 * Copyright 2016-2026 NXP
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/**
 * @file    main.c
 * @brief   Application entry point for SolidHome.
 */
#include <stdio.h>
#include "board.h"
#include "peripherals.h"
#include "pin_mux.h"
#include "clock_config.h"
#include "fsl_debug_console.h"
#include "wlan_mwm.h"
#include "lights.h"
#include "entrances.h"
#include "air.h"
#include "security.h"
#include "mqtt_client.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
/*-----------------------------------------------------------------------------
 AP_SECURITY_MODE:
 0 - Open
 1 - WEP (Open mode)
 2 - WEP (Shared mode)
 3 - WPA-PSK
 4 - WPA2-PSK
 9 - WPA3-SAE
 ----------------------------------------------------------------------------*/
#define AP_SSID          ""
#define AP_PASSPHRASE    ""
#define AP_SECURITY_MODE "4"

#define MQTT_BROKER_HOST         "broker.emqx.io"
#define MQTT_BROKER_PORT       	 1883
#define MQTT_CLIENT_ID           "solidhome_nxp_board"
#define MQTT_TOPIC_LIGHTS_SET    "solidhome/api/lights/set"
#define MQTT_TOPIC_ENTRANCES_SET "solidhome/api/entrances/set"
#define MQTT_TOPIC_SECURITY_SET  "solidhome/api/security/set"
#define MQTT_TOPIC_SECURITY      "solidhome/api/security"
#define MQTT_TOPIC_AIR 		     "solidhome/api/air"
#define MQTT_TOPIC_HEARTBEAT     "solidhome/api/board/heartbeat"
#define HEARTBEAT_INTERVAL_MS    5000U
#define AIR_READ_INTERVAL_MS     3000U
#define SECURITY_POLL_INTERVAL_MS 100U

static mqtt_client_t g_mqtt_client;
static uint32_t s_last_heartbeat_ms = 0;
static uint32_t s_last_air_read_ms = 0;
static uint32_t s_last_security_poll_ms = 0;

/** Sprzętowy licznik milisekund SysTick */
static volatile uint32_t g_systick_ms = 0;

void SysTick_Handler(void) {
	g_systick_ms++;
}

int main(void) {
	BOARD_InitBootPins();
	BOARD_InitBootClocks();
	BOARD_InitBootPeripherals();
#ifndef BOARD_INIT_DEBUG_CONSOLE_PERIPHERAL
	BOARD_InitDebugConsole();
#endif

	/* konfiguracja sprzętowego zegara SysTick na przerwanie co 1 ms (1000 Hz) */
	SysTick_Config(SystemCoreClock / 1000U);

	/** polaczenie z siecia */
	wlan_init(LP_FLEXCOMM5_PERIPHERAL, AP_SSID, AP_PASSPHRASE, AP_SECURITY_MODE);
	while (wlan_get_state() != MWM_CONNECTED);
	wlan_state();

	lights_init();
	entrances_init();
	air_init();
	security_init();

	/* inicializacja i polaczenie z brokerem */
	mqtt_client_init(&g_mqtt_client, MQTT_BROKER_HOST, MQTT_BROKER_PORT, MQTT_CLIENT_ID);

	if (mqtt_client_connect(&g_mqtt_client) == 0) {
		mqtt_client_subscribe(&g_mqtt_client, MQTT_TOPIC_LIGHTS_SET, lights_mqtt_handler);
		mqtt_client_subscribe(&g_mqtt_client, MQTT_TOPIC_ENTRANCES_SET, entrances_mqtt_handler);
		mqtt_client_subscribe(&g_mqtt_client, MQTT_TOPIC_SECURITY_SET, security_mqtt_handler);
		mqtt_client_publish(&g_mqtt_client, MQTT_TOPIC_HEARTBEAT, "{\"status\":\"online\"}");
		s_last_heartbeat_ms = g_systick_ms;
	}

	PRINTF("Starting event loop...\r\n");

	while (1) {
		uint32_t now = g_systick_ms;

		mqtt_client_poll(&g_mqtt_client, now);

		 if (now - s_last_air_read_ms >= AIR_READ_INTERVAL_MS) {
			 if (air_read() && g_mqtt_client.connected) {
				 char air_payload[128];

				 int t_i = (int)airData.temperature;
				 int t_f = (int)((airData.temperature - (float)t_i) * 100.0f);
				 if (t_f < 0) t_f = -t_f;

				 int p_i = (int)airData.pressure;
				 int p_f = (int)((airData.pressure - (float)p_i) * 100.0f);
				 if (p_f < 0) p_f = -p_f;

				 int h_i = (int)airData.humidity;
				 int h_f = (int)((airData.humidity - (float)h_i) * 100.0f);
				 if (h_f < 0) h_f = -h_f;

				 snprintf(air_payload, sizeof(air_payload),
					"{\"temperature\":%d.%02d,\"pressure\":%d.%02d,\"humidity\":%d.%02d}",
					t_i, t_f, p_i, p_f, h_i, h_f);
				 mqtt_client_publish(&g_mqtt_client, MQTT_TOPIC_AIR, air_payload);
			 }
			 s_last_air_read_ms = now;
		 }

		 if (now - s_last_security_poll_ms >= SECURITY_POLL_INTERVAL_MS) {
			 s_last_security_poll_ms = now;
			 if (g_mqtt_client.connected) {
				 char security_payload[128];
				 if (security_poll(security_payload, sizeof(security_payload))) {
					 mqtt_client_publish(&g_mqtt_client, MQTT_TOPIC_SECURITY, security_payload);
				 }
			 }
		 }

		 if (g_mqtt_client.connected && (now - s_last_heartbeat_ms >= HEARTBEAT_INTERVAL_MS)) {
		    mqtt_client_publish(&g_mqtt_client, MQTT_TOPIC_HEARTBEAT, "{\"status\":\"online\"}");
		    s_last_heartbeat_ms = now;
		 }


	}

	return 0;
}
