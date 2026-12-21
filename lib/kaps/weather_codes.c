#include "weather_codes.h"

#include <stddef.h>

static const struct {
  int code;
  const char *text;
} codes[] = {
    {0, "Clear"},          {1, "Mostly clear"},       {2, "Partly cloudy"},      {3, "Overcast"},
    {45, "Fog"},           {48, "Freezing fog"},      {51, "Light drizzle"},     {53, "Drizzle"},
    {55, "Heavy drizzle"}, {56, "Freezing drizzle"},  {57, "Freezing drizzle"},  {61, "Light rain"},
    {63, "Rain"},          {65, "Heavy rain"},        {66, "Freezing rain"},     {67, "Freezing rain"},
    {71, "Light snow"},    {73, "Snow"},              {75, "Heavy snow"},        {77, "Snow grains"},
    {80, "Light showers"}, {81, "Showers"},           {82, "Heavy showers"},     {85, "Snow showers"},
    {86, "Heavy snow showers"}, {95, "Thunderstorm"}, {96, "Thunderstorm, hail"}, {99, "Thunderstorm, hail"},
};

const char *kaps_weather_code_text(int code) {
  for (size_t i = 0; i < sizeof codes / sizeof codes[0]; i++) {
    if (codes[i].code == code) return codes[i].text;
  }
  return "Unknown";
}
