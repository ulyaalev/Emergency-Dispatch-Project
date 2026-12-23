#ifndef HASH_TABLE_H
#define HASH_TABLE_H

#include "Models.h"

struct HashNode {
    Patient data;   // Patient record stored inside this hash bucket chain
    HashNode* next; // Points to the next colliding patient node in the bucket

    // Creates a hash node holding a copy of the given patient
    HashNode(const Patient& p, HashNode* nxt = nullptr) : data(p), next(nxt) {}
};

class HashTable {
private:
    HashNode** buckets; // Dynamic array of linked-list bucket heads
    int bucketCount;    // Total number of buckets in the table

    // Computes a non-negative bucket index from patient ID
    int hashId(int id) const {
        int val = id;
        if (val < 0) val = -val;
        return val % bucketCount;
    }

public:
    // Allocates bucket pointers and initializes all chains to nullptr
    HashTable(int numBuckets = 29) : bucketCount(numBuckets > 0 ? numBuckets : 29) {
        buckets = new HashNode*[bucketCount];
        for (int i = 0; i < bucketCount; i++) {
            buckets[i] = nullptr;
        }
    }

    // Frees every chained node and the bucket array on destruction
    ~HashTable() {
        clear();
        delete[] buckets;
    }

    // Inserts or updates a patient record by ID using separate chaining
    void insert(const Patient& p) {
        int idx = hashId(p.id);
        HashNode* curr = buckets[idx];
        while (curr != nullptr) {
            if (curr->data.id == p.id) {
                curr->data = p;
                return;
            }
            curr = curr->next;
        }
        buckets[idx] = new HashNode(p, buckets[idx]);
    }

    // Searches for a patient by ID and copies their record if found
    bool findById(int id, Patient& outPatient) const {
        int idx = hashId(id);
        HashNode* curr = buckets[idx];
        while (curr != nullptr) {
            if (curr->data.id == id) {
                outPatient = curr->data;
                return true;
            }
            curr = curr->next;
        }
        return false;
    }

    // Finds the first patient matching a blood group such as "O+" or "AB-"
    bool findFirstByBloodGroup(const char* bg, Patient& outPatient) const {
        for (int i = 0; i < bucketCount; i++) {
            HashNode* curr = buckets[i];
            while (curr != nullptr) {
                if (sameText(curr->data.bloodGroup, bg)) {
                    outPatient = curr->data;
                    return true;
                }
                curr = curr->next;
            }
        }
        return false;
    }

    // Deletes a patient entry by ID if present in any chain
    bool removeById(int id) {
        int idx = hashId(id);
        HashNode* curr = buckets[idx];
        HashNode* prev = nullptr;
        while (curr != nullptr) {
            if (curr->data.id == id) {
                if (prev == nullptr) {
                    buckets[idx] = curr->next;
                } else {
                    prev->next = curr->next;
                }
                delete curr;
                return true;
            }
            prev = curr;
            curr = curr->next;
        }
        return false;
    }

    // Deletes all chained nodes across every bucket
    void clear() {
        for (int i = 0; i < bucketCount; i++) {
            HashNode* curr = buckets[i];
            while (curr != nullptr) {
                HashNode* nxt = curr->next;
                delete curr;
                curr = nxt;
            }
            buckets[i] = nullptr;
        }
    }
};

#endif // HASH_TABLE_H