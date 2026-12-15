#ifndef DISPLAY_H
#define DISPLAY_H

#include "AnalogDriver.h"
#include "ILI9341.h"
#include "scd41.h"
#include <stdbool.h>
#include <stdio.h>

void DisplayTelemetry(void);
void DisplayTelemetryValues(float co2, float temp, float rh,
                            float soil_moisture, bool scd_ok, int target_rh,
                            bool atomizer_on);
void ClearTelemetry(void);

#endif /* DISPLAY_H */