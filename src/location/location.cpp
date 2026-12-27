#include "location.h"
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <settings/settings.h>
#include <shared/network_turn.h>
#include <textUtils/textUtils.h>

namespace
{
  // Does the part after the comma ("Lebanon", "LB", "north leb") describe this search result?
  bool matches(JsonObject place, String wanted)
  {
    if (wanted.length() == 0)
      return true;
    if (wanted.equalsIgnoreCase(place["country_code"] | ""))
      return true;
    wanted.toLowerCase();
    for (const char *key : {"country", "admin1"})
    {
      String value = place[key] | "";
      value.toLowerCase();
      if (wanted.length() > 2 && value.indexOf(wanted) >= 0)
        return true;
    }
    return false;
  }

  String label(JsonObject place)
  {
    const String country = place["country"] | "";
    return String(place["name"] | "?") + (country.length() ? ", " + country : String(""));
  }
}

bool setCityByName(const String &text, String &answer)
{
  const int comma = text.indexOf(',');
  String name = comma < 0 ? text : text.substring(0, comma);
  String wanted = comma < 0 ? String("") : text.substring(comma + 1);
  name.trim();
  wanted.trim();
  if (name.length() < 2 || name.length() > 60)
  {
    answer = "Send a city name, for example:\ncity Homs\ncity Tripoli, Lebanon";
    return false;
  }

  answer = "Could not reach the city search. Try again in a minute.";
  if (WiFi.status() != WL_CONNECTED)
    return false;

  String payload;
  {
    NetworkTurn turn;
    HTTPClient http;
    http.begin("http://geocoding-api.open-meteo.com/v1/search?count=10&language=en&format=json&name=" + urlEncode(name));
    http.setConnectTimeout(5000);
    http.setTimeout(5000);
    const int code = http.GET();
    Serial.printf("City search HTTP Code: %d\n", code);
    if (code == HTTP_CODE_OK)
      payload = http.getString();
    http.end();
  }
  if (payload.length() == 0)
    return false;

  StaticJsonDocument<384> filter; // keep only what is used; the full answer is several KB
  for (const char *key : {"name", "country", "country_code", "admin1", "latitude", "longitude"})
    filter["results"][0][key] = true;
  DynamicJsonDocument doc(6144);
  if (deserializeJson(doc, payload, DeserializationOption::Filter(filter)))
    return false;

  JsonArray places = doc["results"];
  if (places.size() == 0)
  {
    answer = "I don't know that city. Check the spelling, and use English letters.";
    return false;
  }
  for (JsonObject place : places)
  {
    if (!matches(place, wanted))
      continue;
    settings::setLocation(label(place), place["latitude"], place["longitude"]);
    answer = label(place);
    return true;
  }

  answer = "I found that name only in other places:";
  int listed = 0;
  for (JsonObject place : places)
  {
    if (++listed > 5)
      break;
    answer += "\n" + label(place);
  }
  return false;
}
