/* WMO weather codes as Open-Meteo sends them, to short condition text. */
#include "check.h"
#include "weather_codes.h"

int main(void) {
  struct {
    int code;
    const char *text;
  } want[] = {
      {0, "Clear"},          {1, "Mostly clear"},     {2, "Partly cloudy"},       {3, "Overcast"},
      {45, "Fog"},           {48, "Freezing fog"},    {51, "Light drizzle"},      {53, "Drizzle"},
      {55, "Heavy drizzle"}, {56, "Freezing drizzle"}, {57, "Freezing drizzle"}, {61, "Light rain"},
      {63, "Rain"},          {65, "Heavy rain"},      {66, "Freezing rain"},      {67, "Freezing rain"},
      {71, "Light snow"},    {73, "Snow"},            {75, "Heavy snow"},         {77, "Snow grains"},
      {80, "Light showers"}, {81, "Showers"},         {82, "Heavy showers"},      {85, "Snow showers"},
      {86, "Heavy snow showers"}, {95, "Thunderstorm"}, {96, "Thunderstorm, hail"}, {99, "Thunderstorm, hail"},
  };
  char name[64];
  for (size_t i = 0; i < sizeof want / sizeof want[0]; i++) {
    snprintf(name, sizeof name, "code %d is %s", want[i].code, want[i].text);
    expect_str(name, kaps_weather_code_text(want[i].code), want[i].text);
  }
  expect_str("an unknown code is Unknown", kaps_weather_code_text(42), "Unknown");
  expect_str("a missing code is Unknown", kaps_weather_code_text(-1), "Unknown");
  expect_str("a huge code is Unknown", kaps_weather_code_text(100000), "Unknown");
  return check_done();
}
