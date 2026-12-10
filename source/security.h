#ifndef SECURITY_H_
#define SECURITY_H_

#include <stddef.h>
#include <stdint.h>
#include "fsl_gpio.h"

/** Liczba obsługiwanych czujników i elementów bezpieczeństwa */
#define SECURITY_COUNT 1

/** Struktura pojedynczego czujnika / elementu systemu bezpieczeństwa */
typedef struct {
	const char *name;
	GPIO_Type *gpio;
	uint32_t pin;
	int enabled;
	int motionState;
} SecuritySensorStruct;

extern SecuritySensorStruct securitySensors[SECURITY_COUNT];

/** Inicjalizacja pinów czujników bezpieczeństwa oraz ustawienie stanu początkowego */
void security_init(void);

/** Handler MQTT obsługujący komendy sterowania elementami bezpieczeństwa z tematu security/set */
void security_mqtt_handler(const char *topic, const char *payload);

/**
 * Odczytuje stan aktywnych czujników i przygotowuje payload JSON przy zmianie stanu.
 * Zwraca 1, jeśli wykryto zmianę stanu i wpisano JSON do out_payload, w przeciwnym razie 0.
 */
int security_poll(char *out_payload, size_t max_len);

#endif /* SECURITY_H_ */
