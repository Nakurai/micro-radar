#include "models/RouteInfo.h"

#include <ArduinoJson.h>

namespace {

    // Prefers IATA code, falls back to ICAO if IATA is missing (small airports often lack one)
    String PreferIataCode(const JsonVariant& airport) {
        const String iata = airport["iata_code"].isNull() ? "" : airport["iata_code"].as<String>();
        if (!iata.isEmpty()) return iata;
        return airport["icao_code"].isNull() ? "" : airport["icao_code"].as<String>();
    }

}

RouteInfo ParseAdsbdbResponse(int statusCode, const String& body) {
    RouteInfo info;

    JsonDocument doc;
    if (deserializeJson(doc, body)) {
        info.outcome = RouteLookupOutcome::Error;
        return info;
    }

    if (statusCode == 404) {
        info.outcome = RouteLookupOutcome::KnownUnknown;
        return info;
    }

    if (statusCode != 200) {
        info.outcome = RouteLookupOutcome::Error;
        return info;
    }

    JsonVariant route = doc["response"]["flightroute"];
    if (route.isNull()) {
        info.outcome = RouteLookupOutcome::Error;
        return info;
    }

    info.origin = PreferIataCode(route["origin"]);
    info.destination = PreferIataCode(route["destination"]);

    if (info.origin.isEmpty() || info.destination.isEmpty()) {
        info.outcome = RouteLookupOutcome::Error;
        return info;
    }

    info.outcome = RouteLookupOutcome::Found;
    return info;
}

RouteInfo ParseHexdbResponse(int statusCode, const String& body) {
    RouteInfo info;

    JsonDocument doc;
    if (deserializeJson(doc, body)) {
        info.outcome = RouteLookupOutcome::Error;
        return info;
    }

    if (statusCode == 404) {
        info.outcome = RouteLookupOutcome::KnownUnknown;
        return info;
    }

    if (statusCode != 200) {
        info.outcome = RouteLookupOutcome::Error;
        return info;
    }

    const String route = doc["route"].isNull() ? "" : doc["route"].as<String>();
    const int separator = route.indexOf('-');
    if (separator <= 0 || separator >= (int)route.length() - 1) {
        info.outcome = RouteLookupOutcome::Error;
        return info;
    }

    info.origin = route.substring(0, separator);
    info.destination = route.substring(separator + 1);
    info.outcome = RouteLookupOutcome::Found;
    return info;
}
