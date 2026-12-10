#include "security.h"
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "peripherals.h"
#include "pin_mux.h"
#include "fsl_debug_console.h"
#include "cJSON.h"

SecuritySensorStruct securitySensors[SECURITY_COUNT] = {
	{
		"motion_sensor",
		BOARD_INITSECURITYSPINS_MOTION_SENSOR_GPIO,
		BOARD_INITSECURITYSPINS_MOTION_SENSOR_PIN,
		0,
		0
	}
};

/**
 * Aktualizuje stan aktywności (enabled) pojedynczego czujnika bezpieczeństwa.
 * Gdy czujnik zostaje wyłączony, zeruje zapamiętany stan ruchu.
 */
static void security_apply_enabled(SecuritySensorStruct *sensor, int state) {
	int normalized = (state != 0) ? 1 : 0;
	sensor->enabled = normalized;

	if (!normalized) {
		sensor->motionState = 0;
	}
}

void security_init(void) {
	BOARD_InitSECURITYsPins();

	for (int i = 0; i < SECURITY_COUNT; i++) {
		securitySensors[i].enabled = 0;
		securitySensors[i].motionState = 0;
	}

	PRINTF("[SECURITY] Initialized %d security sensors\r\n", SECURITY_COUNT);
}

void security_mqtt_handler(const char *topic, const char *payload) {
	(void)topic;
	if (!payload) return;

	cJSON *root = cJSON_Parse(payload);
	if (root == NULL) {
		PRINTF("[SECURITY] Failed to parse JSON payload\r\n");
		return;
	}

	cJSON *target_name = cJSON_GetObjectItem(root, "name");
	cJSON *target_state = cJSON_GetObjectItem(root, "state");

	if (target_name && target_name->valuestring && target_state) {
		int newState = target_state->valueint;
		for (int i = 0; i < SECURITY_COUNT; i++) {
			if (strcmp(securitySensors[i].name, target_name->valuestring) == 0) {
				security_apply_enabled(&securitySensors[i], newState);
				PRINTF("[SECURITY] Target match: %s -> %d\r\n", securitySensors[i].name, securitySensors[i].enabled);
				cJSON_Delete(root);
				return;
			}
		}
	}

	for (int i = 0; i < SECURITY_COUNT; i++) {
		cJSON *item = cJSON_GetObjectItem(root, securitySensors[i].name);
		if (item != NULL) {
			int newState = item->valueint;
			if (newState != securitySensors[i].enabled) {
				security_apply_enabled(&securitySensors[i], newState);
				PRINTF("[SECURITY] Sync match: %s -> %d\r\n", securitySensors[i].name, securitySensors[i].enabled);
			}
		}
	}

	cJSON_Delete(root);
}

int security_poll(char *out_payload, size_t max_len) {
	if (!out_payload || max_len == 0U) {
		return 0;
	}

	for (int i = 0; i < SECURITY_COUNT; i++) {
		SecuritySensorStruct *sensor = &securitySensors[i];
		if (!sensor->enabled) {
			continue;
		}

		int current = (GPIO_PinRead(sensor->gpio, sensor->pin) != 0U) ? 1 : 0;
		if (current != sensor->motionState) {
			sensor->motionState = current;
			snprintf(
				out_payload,
				max_len,
				"{\"name\":\"%s\",\"motion\":%d}",
				sensor->name,
				sensor->motionState
			);
			PRINTF("[SECURITY] State change: %s -> %d\r\n", sensor->name, sensor->motionState);
			return 1;
		}
	}

	return 0;
}
