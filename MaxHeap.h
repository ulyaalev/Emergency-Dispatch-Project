#ifndef MAX_HEAP_H
#define MAX_HEAP_H

#include "Models.h"

class MaxHeap {
private:
    Patient* arr;      // Dynamically allocated array storing patient records in heap order
    int capacity;      // Maximum number of patients the heap can currently hold
    int size;          // Current number of patients stored in the heap
    int nextArrival;   // Counter that stamps each new patient with an arrival number

    // Returns true if patient a should be served before patient b
    // Higher severity wins; on equal severity the earlier arrival wins
    bool higherPriority(const Patient& a, const Patient& b) const {
        if (a.severity != b.severity) {
            return a.severity > b.severity;
        }
        return a.arrivalOrder < b.arrivalOrder;
    }

    // Restores max-heap property upward from index i after insertion
    void heapifyUp(int i) {
        while (i > 0) {
            int parent = (i - 1) / 2;
            if (higherPriority(arr[i], arr[parent])) {
                Patient temp = arr[i];
                arr[i] = arr[parent];
                arr[parent] = temp;
                i = parent;
            } else {
                break;
            }
        }
    }

    // Restores max-heap property downward from index i after removing root
    void heapifyDown(int i) {
        while (true) {
            int left = 2 * i + 1;
            int right = 2 * i + 2;
            int largest = i;

            if (left < size && higherPriority(arr[left], arr[largest])) {
                largest = left;
            }
            if (right < size && higherPriority(arr[right], arr[largest])) {
                largest = right;
            }
            if (largest != i) {
                Patient temp = arr[i];
                arr[i] = arr[largest];
                arr[largest] = temp;
                i = largest;
            } else {
                break;
            }
        }
    }

    // Doubles the dynamic array capacity when full without using STL
    void resize() {
        int newCapacity = capacity * 2;
        Patient* newArr = new Patient[newCapacity];
        for (int i = 0; i < size; i++) {
            newArr[i] = arr[i];
        }
        delete[] arr;
        arr = newArr;
        capacity = newCapacity;
    }

public:
    // Initializes a dynamic max-heap with a starting capacity
    MaxHeap(int cap = 32) : capacity(cap > 0 ? cap : 32), size(0), nextArrival(0) {
        arr = new Patient[capacity];
    }

    // Frees dynamically allocated heap array on destruction
    ~MaxHeap() {
        delete[] arr;
    }

    // Returns true when no patients are waiting in the triage queue
    bool isEmpty() const {
        return size == 0;
    }

    // Returns the number of patients currently in the heap
    int getSize() const {
        return size;
    }

    // Inserts a new patient into the heap and bubbles up by severity then arrival
    // A patient who already has an arrival number (re-pushed) keeps their place in line
    void push(const Patient& p) {
        if (size == capacity) {
            resize();
        }
        arr[size] = p;
        if (arr[size].arrivalOrder < 0) {
            arr[size].arrivalOrder = nextArrival++;
        }
        heapifyUp(size);
        size++;
    }

    // Reads the highest-priority patient without removing them
    bool peek(Patient& outPatient) const {
        if (size == 0) return false;
        outPatient = arr[0];
        return true;
    }

    // Removes and returns the highest-priority patient from the root
    bool pop(Patient& outPatient) {
        if (size == 0) return false;
        outPatient = arr[0];
        size--;
        if (size > 0) {
            arr[0] = arr[size];
            heapifyDown(0);
        }
        return true;
    }

    // Copies the top maxCount patients in true priority order for UI display
    // Works on a temporary copy so the heap itself is never disturbed
    int getSnapshot(Patient* outArr, int maxCount) const {
        int n = (size < maxCount) ? size : maxCount;
        if (n <= 0) return 0;

        Patient* temp = new Patient[size];
        for (int i = 0; i < size; i++) {
            temp[i] = arr[i];
        }

        for (int i = 0; i < n; i++) {
            int best = i;
            for (int j = i + 1; j < size; j++) {
                if (higherPriority(temp[j], temp[best])) {
                    best = j;
                }
            }
            if (best != i) {
                Patient swapTemp = temp[i];
                temp[i] = temp[best];
                temp[best] = swapTemp;
            }
            outArr[i] = temp[i];
        }

        delete[] temp;
        return n;
    }
};

#endif // MAX_HEAP_H