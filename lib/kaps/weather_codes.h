/* WMO weather codes, as Open-Meteo sends them, to short condition text. */
#ifndef KAPS_WEATHER_CODES_H
#define KAPS_WEATHER_CODES_H

/* "Clear", "Rain", "Thunderstorm"...; "Unknown" for a code not in the WMO table. */
const char *kaps_weather_code_text(int code);

#endif
