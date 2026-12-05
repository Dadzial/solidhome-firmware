#include "entrances.h"
#include <string.h>
#include "board.h"
#include "peripherals.h"
#include "pin_mux.h"
#include "fsl_debug_console.h"
#include "cJSON.h"

EntranceStruct entrancesOutputs[ENTRANCES_COUNT] = {
	{
		"garage_gate",
		CTIMER0_PERIPHERAL,
		CTIMER0_PWM_PERIOD_CH,
		kCTIMER_Match_1,
		ENTRANCE_DUTY_CLOSED,
		ENTRANCE_DUTY_OPEN,
		0
	}
};

/**
 * Przelicza stan binarny (0 = zamknięte, 1 = otwarte) na wypełnienie PWM
 * i aktualizuje pozycję serwomechanizmu.
 */
static void entrance_apply_state(EntranceStruct *entrance, int state) {
	int normalized = (state != 0) ? 1 : 0;
	uint8_t duty = normalized ? entrance->dutyOpen : entrance->dutyClosed;

	if (duty < 1U) duty = 2U;
	if (duty > 13U) duty = 12U;

	entrance->state = normalized;
	CTIMER_UpdatePwmDutycycle(
		entrance->timer,
		entrance->periodChannel,
		entrance->pwmChannel,
		duty
	);
}

void entrances_init(void) {
	BOARD_InitPWMsPins();

	for (int i = 0; i < ENTRANCES_COUNT; i++) {
		EntranceStruct *ent = &entrancesOutputs[i];
		uint32_t initialPulse = ((CTIMER0_PWM_PERIOD + 1U) * (uint32_t)ent->dutyClosed) / 100U;

		CTIMER_SetupPwmPeriod(
			ent->timer,
			ent->periodChannel,
			ent->pwmChannel,
			CTIMER0_PWM_PERIOD,
			initialPulse,
			false
		);
		CTIMER_StartTimer(ent->timer);
	}

	PRINTF("[ENTRANCES] Initialized PWM servo channels for %d entrances\r\n", ENTRANCES_COUNT);
}

void entrances_mqtt_handler(const char *topic, const char *payload) {
	(void)topic;
	if (!payload) return;

	cJSON *root = cJSON_Parse(payload);
	if (root == NULL) {
		PRINTF("[ENTRANCES] Failed to parse JSON payload\r\n");
		return;
	}

	cJSON *target_name = cJSON_GetObjectItem(root, "name");
	cJSON *target_state = cJSON_GetObjectItem(root, "state");

	if (target_name && target_name->valuestring && target_state) {
		int newState = target_state->valueint;
		for (int i = 0; i < ENTRANCES_COUNT; i++) {
			if (strcmp(entrancesOutputs[i].name, target_name->valuestring) == 0) {
				entrance_apply_state(&entrancesOutputs[i], newState);
				PRINTF("[ENTRANCES] Target match: %s -> %d\r\n", entrancesOutputs[i].name, entrancesOutputs[i].state);
				cJSON_Delete(root);
				return;
			}
		}
	}

	for (int i = 0; i < ENTRANCES_COUNT; i++) {
		cJSON *item = cJSON_GetObjectItem(root, entrancesOutputs[i].name);
		if (item != NULL) {
			int newState = item->valueint;
			if (newState != entrancesOutputs[i].state) {
				entrance_apply_state(&entrancesOutputs[i], newState);
				PRINTF("[ENTRANCES] Sync match: %s -> %d\r\n", entrancesOutputs[i].name, entrancesOutputs[i].state);
			}
		}
	}

	cJSON_Delete(root);
}
