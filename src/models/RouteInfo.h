#pragma once

#include <Arduino.h>

enum class RouteLookupOutcome { Found, KnownUnknown, Error };

struct RouteInfo {
    RouteLookupOutcome outcome = RouteLookupOutcome::Error;
    String origin;       // IATA code, falls back to ICAO if IATA is empty
    String destination;  // IATA code, falls back to ICAO if IATA is empty
};

// Parses https://api.adsbdb.com/v0/callsign/{callsign}
RouteInfo ParseAdsbdbResponse(int statusCode, const String& body);

// Parses https://hexdb.io/api/v1/route/iata/{callsign}
RouteInfo ParseHexdbResponse(int statusCode, const String& body);
