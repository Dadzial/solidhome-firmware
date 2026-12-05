#ifndef ENTRANCES_H_
#define ENTRANCES_H_

#include <stdint.h>
#include "fsl_ctimer.h"

/** Liczba obsługiwanych wejść (bram i drzwi) */
#define ENTRANCES_COUNT 1

/** Domyślne wypełnienie PWM (w %) dla pozycji zamkniętej (0°) i otwartej (~90°) */
#define ENTRANCE_DUTY_CLOSED 2U
#define ENTRANCE_DUTY_OPEN   7U

/** Struktura pojedynczego wejścia sterowanego serwomechanizmem PWM */
typedef struct {
	const char *name;
	CTIMER_Type *timer;
	ctimer_match_t periodChannel;
	ctimer_match_t pwmChannel;
	uint8_t dutyClosed;
	uint8_t dutyOpen;
	int state;
} EntranceStruct;

extern EntranceStruct entrancesOutputs[ENTRANCES_COUNT];

/** Inicjalizacja pinów PWM, kanałów CTIMER oraz ustawienie pozycji startowej serw */
void entrances_init(void);

/** Handler MQTT obsługujący komendy sterowania wejściami z tematu entrances/set */
void entrances_mqtt_handler(const char *topic, const char *payload);

#endif /* ENTRANCES_H_ */
