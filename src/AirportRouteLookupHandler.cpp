#include "AirportRouteLookupHandler.h"

int AirportRouteLookupHandler::FindCacheIndex(const String& callsign) const
{
    for (size_t i = 0; i < cacheCount; i++) {
        if (cache[i].callsign == callsign) return (int)i;
    }
    return -1;
}

int AirportRouteLookupHandler::FindEvictionSlot()
{
    if (cacheCount < CACHE_CAPACITY)
        return (int)(cacheCount++);

    size_t oldest = 0;
    for (size_t i = 1; i < CACHE_CAPACITY; i++) {
        if (cache[i].lastUsed < cache[oldest].lastUsed) oldest = i;
    }
    return (int)oldest;
}

bool AirportRouteLookupHandler::IsQueued(const String& callsign) const
{
    for (size_t i = 0; i < queueCount; i++) {
        const size_t idx = (queueHead + i) % QUEUE_CAPACITY;
        if (pendingQueue[idx] == callsign) return true;
    }
    return false;
}

void AirportRouteLookupHandler::StoreResult(const String& callsign, const RouteInfo& info)
{
    int idx = FindCacheIndex(callsign);
    if (idx < 0) idx = FindEvictionSlot();

    CacheEntry& entry = cache[idx];
    entry.callsign = callsign;
    entry.outcome = info.outcome;
    entry.lastUsed = millis();

    switch (info.outcome) {
        case RouteLookupOutcome::Found:
            entry.displayString = info.origin + " -> " + info.destination;
            entry.errorUntil = 0;
            break;
        case RouteLookupOutcome::KnownUnknown:
            entry.displayString = "??? -> ???";
            entry.errorUntil = 0;
            break;
        case RouteLookupOutcome::Error:
            entry.displayString = "";
            entry.errorUntil = millis() + ERROR_COOLDOWN_MS;
            break;
    }
}

RouteInfo AirportRouteLookupHandler::CallAdsbdb(const String& callsign)
{
    HttpResult result = http.Get("https://api.adsbdb.com/v0/callsign/" + callsign);
    if (!result.success) {
        RouteInfo info;
        info.outcome = RouteLookupOutcome::Error;
        return info;
    }
    return ParseAdsbdbResponse(result.statusCode, result.response);
}

RouteInfo AirportRouteLookupHandler::CallHexdb(const String& callsign)
{
    HttpResult result = http.Get("https://hexdb.io/api/v1/route/iata/" + callsign);
    if (!result.success) {
        RouteInfo info;
        info.outcome = RouteLookupOutcome::Error;
        return info;
    }
    return ParseHexdbResponse(result.statusCode, result.response);
}

bool AirportRouteLookupHandler::PerformLookup(const String& callsign)
{
    const bool adsbdbFirst = tryAdsbdbFirst;
    tryAdsbdbFirst = !tryAdsbdbFirst; // alternate which service leads next time, regardless of outcome

    RouteInfo info = adsbdbFirst ? CallAdsbdb(callsign) : CallHexdb(callsign);

    if (info.outcome == RouteLookupOutcome::Error) {
        Serial.print("[ROUTE] ");
        Serial.print(callsign);
        Serial.println(adsbdbFirst ? " failed via adsbdb, trying hexdb" : " failed via hexdb, trying adsbdb");
        info = adsbdbFirst ? CallHexdb(callsign) : CallAdsbdb(callsign);
    }

    StoreResult(callsign, info);

    Serial.print("[ROUTE] ");
    Serial.print(callsign);
    switch (info.outcome) {
        case RouteLookupOutcome::Found:
            Serial.print(" -> ");
            Serial.print(info.origin);
            Serial.print(" -> ");
            Serial.println(info.destination);
            break;
        case RouteLookupOutcome::KnownUnknown:
            Serial.println(" has no known route");
            break;
        case RouteLookupOutcome::Error:
            Serial.println(" lookup failed on both services, cooling down");
            break;
    }

    return info.outcome != RouteLookupOutcome::Error;
}

void AirportRouteLookupHandler::Initialise()
{
    lookupInterval = 5000;
    lastLookup = 0;
}

void AirportRouteLookupHandler::Update()
{
    const unsigned long now = millis();
    if (now - lastLookup < lookupInterval) return;
    if (queueCount == 0) return;

    lastLookup = now;

    const String callsign = pendingQueue[queueHead];
    queueHead = (queueHead + 1) % QUEUE_CAPACITY;
    queueCount--;

    PerformLookup(callsign);
}

void AirportRouteLookupHandler::RequestLookup(const String& rawCallsign)
{
    String callsign = rawCallsign;
    callsign.trim();
    if (callsign.isEmpty()) return;

    const int idx = FindCacheIndex(callsign);
    if (idx >= 0) {
        const CacheEntry& entry = cache[idx];
        if (entry.outcome != RouteLookupOutcome::Error) return; // already resolved
        if (millis() < entry.errorUntil) return;                // still cooling down
    }

    if (IsQueued(callsign)) return;
    if (queueCount >= QUEUE_CAPACITY) return; // drop silently, retried next time this aircraft is seen

    const size_t insertIdx = (queueHead + queueCount) % QUEUE_CAPACITY;
    pendingQueue[insertIdx] = callsign;
    queueCount++;
}

bool AirportRouteLookupHandler::TryGetRoute(const String& rawCallsign, String& outDisplayString) const
{
    String callsign = rawCallsign;
    callsign.trim();
    if (callsign.isEmpty()) return false;

    const int idx = FindCacheIndex(callsign);
    if (idx < 0) return false;

    CacheEntry& entry = cache[idx]; // cache array is mutable: LRU bookkeeping on an otherwise read-only query
    if (entry.outcome == RouteLookupOutcome::Error) return false;

    entry.lastUsed = millis();
    outDisplayString = entry.displayString;
    return true;
}
