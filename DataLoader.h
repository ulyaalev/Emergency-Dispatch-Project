#ifndef DATA_LOADER_H
#define DATA_LOADER_H

#include <fstream>
#include <cstdio>
#include <cstring>
#include "../include/Models.h"
#include "../include/Graph.h"
#include "../include/AVLTree.h"
#include "../include/MaxHeap.h"
#include "../include/HashTable.h"

class DataLoader {
private:
    // Checks whether text contains target substring case-insensitively without std::string
    static bool containsIgnoreCase(const char* text, const char* target) {
        if (text == nullptr || target == nullptr) return false;
        int tLen = 0;
        while (target[tLen] != '\0') tLen++;
        if (tLen == 0) return true;

        for (int i = 0; text[i] != '\0'; i++) {
            int k = 0;
            while (text[i + k] != '\0' && k < tLen) {
                char a = text[i + k];
                char b = target[k];
                if (a >= 'A' && a <= 'Z') a = static_cast<char>(a + ('a' - 'A'));
                if (b >= 'A' && b <= 'Z') b = static_cast<char>(b + ('a' - 'A'));
                if (a != b) break;
                k++;
            }
            if (k == tLen) return true;
        }
        return false;
    }

    // Returns true if a line is empty, whitespace-only, or a '#' comment
    static bool isBlankOrComment(const char* line) {
        if (line == nullptr) return true;
        for (int i = 0; line[i] != '\0'; i++) {
            char c = line[i];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
            return (c == '#');
        }
        return true;
    }

    // Parses a pipe-delimited patient record line into a Patient struct
    static bool parsePatientLine(const char* line, Patient& outPatient, int maxNodeId) {
        int id = 0, age = 0, locId = 0;
        char name[48] = {0};
        char blood[8] = {0};
        char symptom[48] = {0};

        int parsed = std::sscanf(line, "%d|%47[^|]|%7[^|]|%47[^|]|%d|%d",
                                 &id, name, blood, symptom, &age, &locId);
        if (parsed != 6) return false;

        if (maxNodeId > 0) {
            if (locId < 1) locId = 1;
            if (locId > maxNodeId) locId = ((locId - 1) % maxNodeId) + 1;
        }

        outPatient.id = id;
        copyText(outPatient.name, 48, name);
        copyText(outPatient.bloodGroup, 8, blood);
        copyText(outPatient.symptom, 48, symptom);
        outPatient.age = age;
        outPatient.locationNodeId = locId;
        outPatient.assignedHospitalId = -1;
        outPatient.severity = calculateSeverityScore(symptom, age);
        return true;
    }

public:
    // Computes an AI rule-based severity score from 1 (low) to 10 (critical)
    static int calculateSeverityScore(const char* symptom, int age) {
        int score = 3;

        if (containsIgnoreCase(symptom, "Chest Pain") ||
            containsIgnoreCase(symptom, "Cardiac") ||
            containsIgnoreCase(symptom, "Stroke") ||
            containsIgnoreCase(symptom, "Breathing")) {
            score = 9;
        } else if (containsIgnoreCase(symptom, "Trauma") ||
                   containsIgnoreCase(symptom, "Bleeding") ||
                   containsIgnoreCase(symptom, "Burn")) {
            score = 8;
        } else if (containsIgnoreCase(symptom, "Fever") ||
                   containsIgnoreCase(symptom, "Infection") ||
                   containsIgnoreCase(symptom, "Dizziness")) {
            score = 5;
        } else if (containsIgnoreCase(symptom, "Fracture") ||
                   containsIgnoreCase(symptom, "Sprain") ||
                   containsIgnoreCase(symptom, "Minor")) {
            score = 4;
        }

        if (age >= 65 || age <= 5) {
            score += 1;
        }
        if (score > 10) score = 10;
        if (score < 1) score = 1;
        return score;
    }

    // Loads map nodes, hospitals into AVL tree, and weighted roads into Graph
    static bool loadCityMap(const char* filepath, Graph& graph, AVLTree& hospitalTree) {
        std::ifstream file(filepath);
        if (!file.is_open()) return false;

        char line[256];
        char token[64];
        int nodeTotal = 0;
        bool foundHeader = false;

        while (file.getline(line, 256)) {
            if (isBlankOrComment(line)) continue;
            if (std::sscanf(line, "%63s %d", token, &nodeTotal) == 2 && sameText(token, "NODES")) {
                foundHeader = true;
                break;
            }
        }
        if (!foundHeader || nodeTotal <= 0) return false;

        int loadedNodes = 0;
        while (loadedNodes < nodeTotal && file.getline(line, 256)) {
            if (isBlankOrComment(line)) continue;

            MapNode node;
            int isHospFlag = 0;
            int hospId = -1;
            int icuBeds = 0;

            if (std::sscanf(line, "%d %47s %f %f %d %d %d",
                            &node.id, node.name, &node.x, &node.y,
                            &isHospFlag, &hospId, &icuBeds) != 7) {
                return false;
            }

            node.isHospital = (isHospFlag == 1);
            node.hospitalId = node.isHospital ? hospId : -1;
            graph.addNode(node);

            if (node.isHospital) {
                Hospital h;
                h.id = hospId;
                copyText(h.name, 48, node.name);
                h.nodeId = node.id;
                h.totalIcuBeds = icuBeds;
                h.availableIcuBeds = icuBeds;
                hospitalTree.insert(h);
            }
            loadedNodes++;
        }
        if (loadedNodes < nodeTotal) return false;

        int roadTotal = 0;
        bool foundRoads = false;
        while (file.getline(line, 256)) {
            if (isBlankOrComment(line)) continue;
            if (std::sscanf(line, "%63s %d", token, &roadTotal) == 2 && sameText(token, "ROADS")) {
                foundRoads = true;
                break;
            }
        }
        if (!foundRoads || roadTotal < 0) return false;

        int loadedRoads = 0;
        while (loadedRoads < roadTotal && file.getline(line, 256)) {
            if (isBlankOrComment(line)) continue;

            int u = 0, v = 0;
            float w = 0.f;
            if (std::sscanf(line, "%d %d %f", &u, &v, &w) != 3) {
                return false;
            }
            graph.addRoad(u, v, w);
            loadedRoads++;
        }

        return loadedRoads == roadTotal;
    }

    // Loads emergency patients into both MaxHeap triage queue and HashTable lookup
    static bool loadPatients(const char* filepath, MaxHeap& triageHeap, HashTable& patientTable, int maxNodeId = 0) {
        std::ifstream file(filepath);
        if (!file.is_open()) return false;

        char line[256];
        int total = 0;
        bool foundTotal = false;
        while (file.getline(line, 256)) {
            if (isBlankOrComment(line)) continue;
            if (std::sscanf(line, "%d", &total) == 1 && total > 0) {
                foundTotal = true;
                break;
            }
        }
        if (!foundTotal) return false;

        int loaded = 0;
        int arrivalSeq = 0;
        while (loaded < total && file.getline(line, 256)) {
            if (isBlankOrComment(line)) continue;

            Patient p;
            if (parsePatientLine(line, p, maxNodeId)) {
                p.arrivalOrder = arrivalSeq++;
                triageHeap.push(p);
                patientTable.insert(p);
                loaded++;
            }
        }
        return loaded > 0;
    }
};

#endif // DATA_LOADER_H