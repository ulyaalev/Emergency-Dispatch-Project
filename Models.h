#ifndef MODELS_H
#define MODELS_H

// Simple C-style text helpers (No std::string)
inline void copyText(char* dest, int maxLen, const char* src) {
    if (dest == nullptr || maxLen <= 0) return;
    if (src == nullptr) {
        dest[0] = '\0';
        return;
    }
    int i = 0;
    while (i < maxLen - 1 && src[i] != '\0') {
        dest[i] = src[i];
        i++;
    }
    dest[i] = '\0';
}

inline bool sameText(const char* a, const char* b) {
    if (a == nullptr || b == nullptr) return false;
    int i = 0;
    while (a[i] != '\0' && b[i] != '\0') {
        if (a[i] != b[i]) return false;
        i++;
    }
    return a[i] == '\0' && b[i] == '\0';
}

struct MapNode {
    int id;
    char name[48];
    float x;
    float y;
    bool isHospital;
    int hospitalId;

    MapNode()
        : id(-1), x(0.f), y(0.f), isHospital(false), hospitalId(-1) {
        name[0] = '\0';
    }
};

struct RoadEdge {
    int toNodeId;
    float weight;         // Travel time / distance cost
    bool isHighlighted;   // True when part of active Dijkstra path
    RoadEdge* next;       // For adjacency list chaining

    RoadEdge()
        : toNodeId(-1), weight(1.f), isHighlighted(false), next(nullptr) {}

    RoadEdge(int toId, float w, RoadEdge* nxt = nullptr)
        : toNodeId(toId), weight(w), isHighlighted(false), next(nxt) {}
};

struct Patient {
    int id;
    char name[48];
    char bloodGroup[8];
    char symptom[48];
    int age;
    int severity;           // 1 (low) to 10 (critical)
    int locationNodeId;     // Emergency origin node on map
    int assignedHospitalId; // Target hospital once dispatched (-1 if none)
    int arrivalOrder;       // Order in which patient entered triage queue (-1 = not yet assigned)

    Patient()
        : id(-1), age(0), severity(1), locationNodeId(-1), assignedHospitalId(-1), arrivalOrder(-1) {
        name[0] = '\0';
        bloodGroup[0] = '\0';
        symptom[0] = '\0';
    }
};

struct Hospital {
    int id;
    char name[48];
    int nodeId;
    int totalIcuBeds;
    int availableIcuBeds;

    Hospital()
        : id(-1), nodeId(-1), totalIcuBeds(0), availableIcuBeds(0) {
        name[0] = '\0';
    }

    bool hasAvailableBed() const {
        return availableIcuBeds > 0;
    }
};

#endif // MODELS_H