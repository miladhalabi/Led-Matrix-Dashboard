#include "weather.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <settings/settings.h>
#include <shared/network_turn.h>

SharedString weatherTemp("--");
SharedString weatherGlyph;

bool fetchWeather() {
    bool success = false;
    if (WiFi.status() == WL_CONNECTED) {
        NetworkTurn turn;
        HTTPClient http;
        const Settings place = settings::get();

        // Using http instead of https to save RAM. timezone=auto adds the local UTC offset to the reply.
        char url[192];
        snprintf(url, sizeof(url), "http://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f&current=temperature_2m,weather_code,is_day&timezone=auto",
                 place.latitude, place.longitude);

        http.begin(url);
        http.setConnectTimeout(5000);
        http.setTimeout(5000);
        int httpResponseCode = http.GET();
        
        Serial.print("Weather HTTP Code: ");
        Serial.println(httpResponseCode);
        Serial.print("Free Heap before parse: ");
        Serial.println(ESP.getFreeHeap());

        if (httpResponseCode == HTTP_CODE_OK) {
            String payload = http.getString();
            Serial.println("Weather Payload: " + payload);
            
            DynamicJsonDocument doc(4096);
            DeserializationError error = deserializeJson(doc, payload);
            
            const Settings now = settings::get();
            if (now.latitude != place.latitude || now.longitude != place.longitude) {
                Serial.println("The city changed meanwhile, ignoring this weather.");
            } else if (!error && doc["current"]["temperature_2m"].is<float>()) {
                if (doc["utc_offset_seconds"].is<int>())
                    settings::setUtcOffset(doc["utc_offset_seconds"]);
                float temp = doc["current"]["temperature_2m"];
                int code = doc["current"]["weather_code"];
                int isDay = doc["current"]["is_day"];
                
                weatherTemp.set(String((int)round(temp)) + "C");
                
                // Map WMO Weather Codes to custom glyphs
                // 0: Clear sky -> \x03 (Sun) or \x06 (Moon)
                
                if (code == 0) {
                    weatherGlyph.set((isDay == 1) ? "\x03" : "\x06"); // Sun or Moon
                } else if (code >= 1 && code <= 3) {
                    weatherGlyph.set("\x04"); // Cloud
                } else if (code >= 45 && code <= 48) {
                    weatherGlyph.set("\x04"); // Cloud (Fog)
                } else if (code >= 51) {
                    weatherGlyph.set("\x05"); // Rain/Storm
                } else {
                    weatherGlyph.set("");
                }
                
                Serial.print("Weather updated: ");
                Serial.print(weatherTemp.get());
                Serial.print(" Code: ");
                Serial.println(code);
                success = true;
            } else {
                Serial.print("deserializeJson() failed: ");
                Serial.println(error.c_str());
            }
        } else {
            Serial.print("Weather fetch error: ");
            Serial.println(httpResponseCode);
        }
        http.end();
    }
    return success;
}
