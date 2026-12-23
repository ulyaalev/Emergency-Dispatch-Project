#ifndef DOUBLY_LINKED_LIST_H
#define DOUBLY_LINKED_LIST_H

struct DListNode {
    int data;        // Stores a node ID or patient ID in this list entry
    DListNode* prev; // Points to the previous node in the sequence
    DListNode* next; // Points to the next node in the sequence

    // Initializes a new doubly linked list node with given data and null links
    DListNode(int val) : data(val), prev(nullptr), next(nullptr) {}
};

class DoublyLinkedList {
private:
    DListNode* head; // Points to the first node in the list
    DListNode* tail; // Points to the last node in the list
    int count;       // Tracks how many elements are currently stored

public:
    // Initializes an empty doubly linked list
    DoublyLinkedList() : head(nullptr), tail(nullptr), count(0) {}

    // Frees all dynamically allocated nodes when the list is destroyed
    ~DoublyLinkedList() {
        clear();
    }

    // Returns true if the list currently has zero elements
    bool isEmpty() const {
        return count == 0;
    }

    // Returns the total number of elements stored in the list
    int size() const {
        return count;
    }

    // Appends a new value at the back of the list in O(1) time
    void pushBack(int val) {
        DListNode* newNode = new DListNode(val);
        if (tail == nullptr) {
            head = tail = newNode;
        } else {
            tail->next = newNode;
            newNode->prev = tail;
            tail = newNode;
        }
        count++;
    }

    // Inserts a new value at the front of the list in O(1) time
    void pushFront(int val) {
        DListNode* newNode = new DListNode(val);
        if (head == nullptr) {
            head = tail = newNode;
        } else {
            newNode->next = head;
            head->prev = newNode;
            head = newNode;
        }
        count++;
    }

    // Removes the first matching value and reconnects neighboring pointers
    bool removeValue(int val) {
        DListNode* curr = head;
        while (curr != nullptr && curr->data != val) {
            curr = curr->next;
        }
        if (curr == nullptr) return false;

        if (curr->prev != nullptr) {
            curr->prev->next = curr->next;
        } else {
            head = curr->next;
        }

        if (curr->next != nullptr) {
            curr->next->prev = curr->prev;
        } else {
            tail = curr->prev;
        }

        delete curr;
        count--;
        return true;
    }

    // Returns the element at a given 0-based index, or -1 if out of range
    int getAt(int index) const {
        if (index < 0 || index >= count) return -1;
        DListNode* curr = head;
        for (int i = 0; i < index; i++) {
            curr = curr->next;
        }
        return curr->data;
    }

    // Returns the element at a given index counted from the BACK (0 = last element), or -1 if out of range
    // Walks tail -> head using the prev pointers, which is what makes this list doubly linked
    int getFromBack(int indexFromBack) const {
        if (indexFromBack < 0 || indexFromBack >= count) return -1;
        DListNode* curr = tail;
        for (int i = 0; i < indexFromBack; i++) {
            curr = curr->prev;
        }
        return curr->data;
    }

    // Deletes every node from memory and resets head, tail, and count
    void clear() {
        DListNode* curr = head;
        while (curr != nullptr) {
            DListNode* nextNode = curr->next;
            delete curr;
            curr = nextNode;
        }
        head = tail = nullptr;
        count = 0;
    }
};

#endif // DOUBLY_LINKED_LIST_H