#pragma once

#include <Arduino.h>

#include "HttpRequestManager.h"
#include "models/RouteInfo.h"

// Looks up departure/arrival airports for aircraft callsigns via adsbdb.com and hexdb.io,
// alternating between the two to spread load. Results are cached in RAM (fixed capacity,
// LRU eviction) since the same callsigns recur for a radar watching a fixed location.
class AirportRouteLookupHandler
{
private:
    static constexpr size_t CACHE_CAPACITY = 400;
    static constexpr size_t QUEUE_CAPACITY = 16;
    static constexpr unsigned long ERROR_COOLDOWN_MS = 10UL * 60UL * 1000UL;

    struct CacheEntry {
        String callsign;                                    // trimmed; empty = free slot
        RouteLookupOutcome outcome = RouteLookupOutcome::Error;
        String displayString;                                // pre-formatted "CDG -> YYZ" or "??? -> ???"
        unsigned long lastUsed = 0;                          // drives LRU eviction
        unsigned long errorUntil = 0;                        // only meaningful when outcome == Error
    };

    mutable CacheEntry cache[CACHE_CAPACITY];
    size_t cacheCount = 0;

    String pendingQueue[QUEUE_CAPACITY];
    size_t queueHead = 0;
    size_t queueCount = 0;

    bool tryAdsbdbFirst = true;

    unsigned long lookupInterval = 5000;
    unsigned long lastLookup = 0;

    HttpRequestManager& http;

    int FindCacheIndex(const String& callsign) const;
    int FindEvictionSlot();
    bool IsQueued(const String& callsign) const;
    void StoreResult(const String& callsign, const RouteInfo& info);
    RouteInfo CallAdsbdb(const String& callsign);
    RouteInfo CallHexdb(const String& callsign);
    bool PerformLookup(const String& callsign);

public:
    explicit AirportRouteLookupHandler(HttpRequestManager& httpManager) : http(httpManager) {}
    ~AirportRouteLookupHandler() = default;

    void Initialise();
    void Update();
    void RequestLookup(const String& rawCallsign);
    [[nodiscard]] bool TryGetRoute(const String& rawCallsign, String& outDisplayString) const;
};
