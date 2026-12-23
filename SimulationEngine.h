#ifndef SIMULATION_ENGINE_H
#define SIMULATION_ENGINE_H

#include <cstdlib>
#include <cstdio>
#include <ctime>
#include "../include/Models.h"
#include "../include/DoublyLinkedList.h"
#include "../include/MaxHeap.h"
#include "../include/HashTable.h"
#include "../include/AVLTree.h"
#include "../include/Graph.h"
#include "DataLoader.h"

class SimulationEngine {
private:
    // Seconds between ICU bed releases (every hospital regains one bed per interval)
    static constexpr float BED_RELEASE_INTERVAL = 30.f;

    Graph cityGraph;                  // Weighted road network and city/hospital map nodes
    AVLTree hospitalTree;             // Self-balancing tree tracking hospital ICU bed counts
    MaxHeap triageQueue;              // Priority queue ordering waiting patients by severity
    HashTable patientLookup;          // Chained hash table for quick patient lookup by ID/blood
    DoublyLinkedList activeRoute;     // Ordered node IDs along the active ambulance shortest path
    DoublyLinkedList treatedHistory;  // History log of IDs for patients who completed dispatch

    Patient currentPatient;           // Patient currently assigned to an active dispatch
    Hospital targetHospital;          // Hospital receiving the active emergency dispatch
    bool hasActiveDispatch;           // True while an ambulance dispatch is currently active
    bool lastDispatchMassMode;        // True if the last dispatch used mass casualty scoring
    int incidentPatientIds[64];       // IDs of accident/fire casualties still waiting for dispatch
    int incidentGroupOf[64];          // Which accident/fire each stored casualty belongs to
    int incidentPatientCount;         // How many of those IDs are stored
    int nextIncidentGroup;            // Counter used to label each new accident/fire
    float bedReleaseTimer;            // Seconds since the last ICU bed release
    float activeRouteCost;            // Shortest route distance/time cost for current dispatch
    int nextGeneratedId;              // Next unique ID for dynamically spawned emergencies
    bool seededRandom;                // Ensures random generator is seeded once per run

    // Seeds pseudo-random generator once using current system time
    void ensureSeeded() {
        if (!seededRandom) {
            std::srand(static_cast<unsigned int>(std::time(nullptr)));
            seededRandom = true;
        }
    }

    // Returns a random integer inclusively between minVal and maxVal
    int randomInt(int minVal, int maxVal) {
        ensureSeeded();
        if (maxVal <= minVal) return minVal;
        return minVal + (std::rand() % (maxVal - minVal + 1));
    }

    // True if this patient belongs to an accident/fire (any incident, in any queue position)
    bool isIncidentPatient(int patientId) const {
        for (int i = 0; i < incidentPatientCount; i++) {
            if (incidentPatientIds[i] == patientId) return true;
        }
        return false;
    }

    // Forgets an incident casualty once they have been dispatched
    void removeIncidentPatient(int patientId) {
        for (int i = 0; i < incidentPatientCount; i++) {
            if (incidentPatientIds[i] == patientId) {
                incidentPatientIds[i] = incidentPatientIds[incidentPatientCount - 1];
                incidentGroupOf[i] = incidentGroupOf[incidentPatientCount - 1];
                incidentPatientCount--;
                return;
            }
        }
    }

    // Returns the accident/fire group of a casualty, or -1 if the patient is not part of one
    int incidentGroupFor(int patientId) const {
        for (int i = 0; i < incidentPatientCount; i++) {
            if (incidentPatientIds[i] == patientId) return incidentGroupOf[i];
        }
        return -1;
    }

    // How many casualties of one accident/fire are still waiting for dispatch
    int countIncidentGroup(int group) const {
        int total = 0;
        for (int i = 0; i < incidentPatientCount; i++) {
            if (incidentGroupOf[i] == group) total++;
        }
        return total;
    }

    // Remembers an incident casualty (oldest entry is dropped if the list is full)
    void addIncidentPatient(int patientId, int group) {
        if (incidentPatientCount >= 64) {
            for (int i = 1; i < incidentPatientCount; i++) {
                incidentPatientIds[i - 1] = incidentPatientIds[i];
                incidentGroupOf[i - 1] = incidentGroupOf[i];
            }
            incidentPatientCount--;
        }
        incidentPatientIds[incidentPatientCount] = patientId;
        incidentGroupOf[incidentPatientCount] = group;
        incidentPatientCount++;
    }

    // True if the given map node is where one of the hospitals is located
    bool isHospitalNode(int nodeId) const {
        Hospital all[64];
        int total = hospitalTree.getAllSorted(all, 64);
        for (int i = 0; i < total; i++) {
            if (all[i].nodeId == nodeId) return true;
        }
        return false;
    }

    // Picks a random map node for an emergency, preferring road junctions over hospital nodes
    int pickRandomEmergencyNode() {
        int nodeTotal = cityGraph.getNodeCount();
        MapNode candidate;
        if (nodeTotal <= 0) return 1;
        for (int tries = 0; tries < 40; tries++) {
            if (cityGraph.getNodeAt(randomInt(0, nodeTotal - 1), candidate) && !isHospitalNode(candidate.id)) {
                return candidate.id;
            }
        }
        if (cityGraph.getNodeAt(0, candidate)) return candidate.id;
        return 1;
    }

    // Finds the closest road junction (non-hospital neighbour) next to the given node
    int nearestJunctionTo(int nodeId) {
        int idx = cityGraph.getNodeIndex(nodeId);
        RoadEdge* edge = cityGraph.getAdjacencyHead(idx);
        int bestId = -1;
        float bestW = 0.f;
        while (edge != nullptr) {
            if (!isHospitalNode(edge->toNodeId)) {
                if (bestId == -1 || edge->weight < bestW) {
                    bestId = edge->toNodeId;
                    bestW = edge->weight;
                }
            }
            edge = edge->next;
        }
        return (bestId != -1) ? bestId : pickRandomEmergencyNode();
    }

    // Moves every queued patient whose pickup point is a hospital to the nearest road junction
    void relocatePatientsFromHospitals() {
        int total = triageQueue.getSize();
        if (total <= 0) return;
        Patient* all = new Patient[total];
        int n = 0;
        Patient p;
        while (n < total && triageQueue.pop(p)) {
            all[n++] = p;
        }
        for (int i = 0; i < n; i++) {
            if (isHospitalNode(all[i].locationNodeId)) {
                all[i].locationNodeId = nearestJunctionTo(all[i].locationNodeId);
                patientLookup.insert(all[i]); // keep the hash table copy in sync with the new location
            }
            triageQueue.push(all[i]); // arrivalOrder is kept, so queue order stays fair
        }
        delete[] all;
    }

public:
    // Initializes simulation state and defaults with zero STL containers
    SimulationEngine()
        : hasActiveDispatch(false), lastDispatchMassMode(false),
          incidentPatientCount(0), nextIncidentGroup(0), bedReleaseTimer(0.f), activeRouteCost(0.f),
          nextGeneratedId(121), seededRandom(false) {}

    // Loads map, hospitals, and initial patient records from data files
    bool initialize(const char* mapPath, const char* patientsPath) {
        hasActiveDispatch = false;
        lastDispatchMassMode = false;
        incidentPatientCount = 0;
        nextIncidentGroup = 0;
        bedReleaseTimer = 0.f;
        activeRouteCost = 0.f;
        activeRoute.clear();
        treatedHistory.clear();

        bool okMap = DataLoader::loadCityMap(mapPath, cityGraph, hospitalTree);
        bool okPatients = DataLoader::loadPatients(patientsPath, triageQueue, patientLookup);
        if (okMap && okPatients) {
            relocatePatientsFromHospitals();
        }
        return okMap && okPatients;
    }

    // Spawns a live emergency patient and pushes them into MaxHeap and HashTable
    // If forcedSymptom is given the patient gets exactly that symptom, otherwise a random one
    // If forcedNodeId >= 0 the patient appears at that node, otherwise at a random node
    Patient spawnEmergency(const char* forcedSymptom, int forcedNodeId = -1) {
        const char* names[10] = {
            "Areeba Siddiqui", "Danish Naveed", "Hira Mahmood", "Umer Farooq", "Kiran Tariq",
            "Raza Abbas", "Mahnoor Khalid", "Zubair Ahmed", "Sidra Iqbal", "Salman Haider"
        };
        const char* bloodGroups[8] = {
            "O+", "O-", "A+", "A-", "B+", "B-", "AB+", "AB-"
        };
        const char* symptoms[10] = {
            "Chest Pain", "Cardiac Arrest", "Breathing Distress", "Road Trauma",
            "Severe Bleeding", "Burn Injury", "High Fever", "Dizziness",
            "Minor Fracture", "Stroke Symptoms"
        };

        Patient p;
        p.id = nextGeneratedId++;
        copyText(p.name, 48, names[randomInt(0, 9)]);
        copyText(p.bloodGroup, 8, bloodGroups[randomInt(0, 7)]);
        if (forcedSymptom != nullptr) {
            copyText(p.symptom, 48, forcedSymptom);
        } else {
            copyText(p.symptom, 48, symptoms[randomInt(0, 9)]);
        }
        p.age = randomInt(3, 78);
        p.assignedHospitalId = -1;

        p.locationNodeId = (forcedNodeId >= 0) ? forcedNodeId : pickRandomEmergencyNode();

        p.severity = DataLoader::calculateSeverityScore(p.symptom, p.age);

        triageQueue.push(p);
        patientLookup.insert(p);

        // Read back the copy stored in the heap so the caller sees the real arrivalOrder
        Patient top;
        Patient snap[64];
        int n = triageQueue.getSnapshot(snap, 64);
        for (int i = 0; i < n; i++) {
            if (snap[i].id == p.id) {
                top = snap[i];
                return top;
            }
        }
        return p;
    }

    // Spawns a live emergency patient with a random symptom
    Patient spawnRandomEmergency() {
        return spawnEmergency(nullptr);
    }

    // Spawns an accident or fire: 5-6 patients appear at the SAME map node at once
    // Returns the casualty count; outEventName and outNodeId describe the incident
    int spawnMassCasualtyEvent(const char** outEventName, int* outNodeId,
                               int* outFirstId = nullptr, int* outLastId = nullptr) {
        const char* accidentSymptoms[4] = {"Road Trauma", "Severe Bleeding", "Minor Fracture", "Dizziness"};
        const char* fireSymptoms[4] = {"Burn Injury", "Breathing Distress", "Burn Injury", "Severe Bleeding"};

        bool isFire = (randomInt(0, 1) == 1);
        int count = randomInt(5, 6);

        int nodeId = pickRandomEmergencyNode();

        int group = nextIncidentGroup++;
        for (int i = 0; i < count; i++) {
            const char* sym = isFire ? fireSymptoms[randomInt(0, 3)] : accidentSymptoms[randomInt(0, 3)];
            Patient victim = spawnEmergency(sym, nodeId);
            addIncidentPatient(victim.id, group);
            if (i == 0 && outFirstId != nullptr) *outFirstId = victim.id;
            if (outLastId != nullptr) *outLastId = victim.id;
        }

        if (outEventName != nullptr) *outEventName = isFire ? "Fire" : "Accident";
        if (outNodeId != nullptr) *outNodeId = nodeId;
        return count;
    }

    // True when the next patient to be dispatched belongs to the current accident/fire
    bool nextDispatchIsMassCasualty() const {
        Patient top;
        if (!triageQueue.peek(top)) return false;
        return isIncidentPatient(top.id);
    }

    // Pops highest-priority patient, picks the best hospital (nearest with beds, or
    // distance-vs-beds score during a mass casualty event), and computes the shortest route
    bool dispatchNextEmergency() {
        if (triageQueue.isEmpty()) return false;

        Patient nextP;
        if (!triageQueue.pop(nextP)) {
            return false;
        }

        // One Dijkstra run gives the distance from the patient to every node
        int nodeTotal = cityGraph.getNodeCount();
        float* dist = new float[nodeTotal];
        if (!cityGraph.computeDistancesFrom(nextP.locationNodeId, dist, nodeTotal)) {
            delete[] dist;
            triageQueue.push(nextP);
            return false;
        }

        // Patient belongs to an accident/fire: keep the whole group at ONE hospital if it can take them all
        int group = incidentGroupFor(nextP.id);
        bool massMode = (group >= 0);
        int minBeds = 1;
        if (massMode) {
            minBeds = countIncidentGroup(group); // casualties of this incident still to be dispatched (incl. this one)
            if (minBeds < 1) minBeds = 1;
        }

        // AVL range query: hospitals with enough free beds for the whole remaining group
        // If no hospital can take everybody, fall back to any hospital with a free bed
        Hospital candidates[64];
        int candidateCount = hospitalTree.getHospitalsWithMinBeds(minBeds, candidates, 64);
        if (candidateCount == 0 && minBeds > 1) {
            candidateCount = hospitalTree.getHospitalsWithMinBeds(1, candidates, 64);
        }

        // Nearest candidate wins (more free beds breaks an exact tie)
        Hospital bestHosp;
        bool found = false;
        float bestScore = 0.f;
        for (int i = 0; i < candidateCount; i++) {
            int nodeIdx = cityGraph.getNodeIndex(candidates[i].nodeId);
            if (nodeIdx < 0) continue;

            float d = dist[nodeIdx];
            if (d >= 1e29f) continue; // unreachable from the patient's location

            float score = d;
            bool betterTie = found && (score - bestScore < 0.0001f && score - bestScore > -0.0001f) &&
                             candidates[i].availableIcuBeds > bestHosp.availableIcuBeds;
            if (!found || score < bestScore - 0.0001f || betterTie) {
                bestScore = score;
                bestHosp = candidates[i];
                found = true;
            }
        }
        delete[] dist;

        if (!found) {
            triageQueue.push(nextP); // keeps original arrival position in queue
            return false;
        }

        DoublyLinkedList computedPath;
        float pathCost = 0.f;
        if (!cityGraph.findShortestPath(nextP.locationNodeId, bestHosp.nodeId, computedPath, pathCost)) {
            triageQueue.push(nextP);
            return false;
        }

        int updatedBeds = bestHosp.availableIcuBeds - 1;
        hospitalTree.updateAvailableBeds(bestHosp.id, updatedBeds);
        bestHosp.availableIcuBeds = (updatedBeds < 0) ? 0 : updatedBeds;

        nextP.assignedHospitalId = bestHosp.id;
        patientLookup.insert(nextP);

        activeRoute.clear();
        for (int i = 0; i < computedPath.size(); i++) {
            activeRoute.pushBack(computedPath.getAt(i));
        }
        cityGraph.highlightPath(activeRoute);

        currentPatient = nextP;
        targetHospital = bestHosp;
        activeRouteCost = pathCost;
        lastDispatchMassMode = massMode;
        if (massMode) removeIncidentPatient(nextP.id);
        hasActiveDispatch = true;
        return true;
    }

    // Completes the active dispatch and records the patient ID in treated history
    bool completeCurrentDispatch() {
        if (!hasActiveDispatch) return false;
        treatedHistory.pushBack(currentPatient.id);
        cityGraph.clearHighlights();
        activeRoute.clear();
        hasActiveDispatch = false;
        activeRouteCost = 0.f;
        return true;
    }

    // Looks a patient up in the hash table and writes a one-line status, e.g. "#112 Fatima Shah, Sev 10: Treated at MH_Rwp"
    // Returns false if no patient with that ID exists
    bool describePatient(int id, char* out, int maxLen) {
        Patient p;
        if (!patientLookup.findById(id, p)) return false;

        char hospName[48];
        hospName[0] = '\0';
        if (p.assignedHospitalId >= 0) {
            Hospital all[64];
            int total = hospitalTree.getAllSorted(all, 64);
            for (int i = 0; i < total; i++) {
                if (all[i].id == p.assignedHospitalId) {
                    copyText(hospName, 48, all[i].name);
                    break;
                }
            }
        }

        bool treated = false;
        for (int i = 0; i < treatedHistory.size(); i++) {
            if (treatedHistory.getAt(i) == id) {
                treated = true;
                break;
            }
        }

        char status[80];
        if (hasActiveDispatch && currentPatient.id == id) {
            std::snprintf(status, sizeof(status), "En route to %s", hospName);
        } else if (treated) {
            std::snprintf(status, sizeof(status), "Treated at %s", hospName);
        } else if (p.assignedHospitalId >= 0) {
            std::snprintf(status, sizeof(status), "Dispatched to %s", hospName);
        } else {
            std::snprintf(status, sizeof(status), "Waiting in queue");
        }

        std::snprintf(out, maxLen, "#%d %s, Sev %d: %s", p.id, p.name, p.severity, status);
        return true;
    }

    // Fills out[0..] with one-line summaries of the most recently treated patients, newest first
    // The treated history list is read from its tail backwards (prev pointers)
    int getRecentTreated(char out[][96], int maxLines) {
        int written = 0;
        for (int i = 0; i < maxLines; i++) {
            int id = treatedHistory.getFromBack(i);
            if (id < 0) break;
            if (describePatient(id, out[written], 96)) written++;
        }
        return written;
    }

    // Call every frame: after BED_RELEASE_INTERVAL seconds every hospital below capacity regains one ICU bed
    // Returns how many hospitals got a bed back (0 most frames)
    int tickBedRelease(float dt) {
        bedReleaseTimer += dt;
        if (bedReleaseTimer < BED_RELEASE_INTERVAL) return 0;
        bedReleaseTimer = 0.f;

        Hospital all[64];
        int total = hospitalTree.getAllSorted(all, 64);
        int freed = 0;
        for (int i = 0; i < total; i++) {
            if (all[i].availableIcuBeds < all[i].totalIcuBeds) {
                hospitalTree.updateAvailableBeds(all[i].id, all[i].availableIcuBeds + 1);
                freed++;
            }
        }
        return freed;
    }

    // Finds a patient record by ID in O(1) average time via the hash table
    bool findPatientById(int id, Patient& outPatient) const {
        return patientLookup.findById(id, outPatient);
    }

    // Finds a patient matching the given blood group via the hash table
    bool findPatientByBloodGroup(const char* bloodGroup, Patient& outPatient) const {
        return patientLookup.findFirstByBloodGroup(bloodGroup, outPatient);
    }

    // Exposes read/write references to core structures for rendering and inspection
    Graph& getGraph() { return cityGraph; }
    AVLTree& getHospitalTree() { return hospitalTree; }
    MaxHeap& getTriageQueue() { return triageQueue; }
    DoublyLinkedList& getActiveRoute() { return activeRoute; }
    DoublyLinkedList& getTreatedHistory() { return treatedHistory; }
    bool isDispatchActive() const { return hasActiveDispatch; }
    bool wasLastDispatchMassCasualty() const { return lastDispatchMassMode; }
    Patient getCurrentPatient() const { return currentPatient; }
    Hospital getTargetHospital() const { return targetHospital; }
    float getActiveRouteCost() const { return activeRouteCost; }
};

#endif // SIMULATION_ENGINE_H