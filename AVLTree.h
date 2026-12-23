#ifndef AVL_TREE_H
#define AVL_TREE_H

#include "Models.h"

struct AVLNode {
    Hospital data;  // Hospital record including available ICU bed count
    AVLNode* left;  // Points to left subtree with smaller or equal ICU beds
    AVLNode* right; // Points to right subtree with larger ICU beds
    int height;     // Stores the height of this node for balance calculation

    // Creates a leaf AVL node holding a copy of the given hospital
    AVLNode(const Hospital& h)
        : data(h), left(nullptr), right(nullptr), height(1) {}
};

class AVLTree {
private:
    AVLNode* root; // Root pointer of the self-balancing hospital tree

    // Returns node height safely even when the pointer is null
    int getHeight(AVLNode* node) const {
        return (node == nullptr) ? 0 : node->height;
    }

    // Returns the balance factor (left height minus right height)
    int getBalance(AVLNode* node) const {
        return (node == nullptr) ? 0 : (getHeight(node->left) - getHeight(node->right));
    }

    // Returns the larger of two integer values
    int maxInt(int a, int b) const {
        return (a > b) ? a : b;
    }

    // Performs a right rotation to fix left-heavy imbalance safely
    AVLNode* rotateRight(AVLNode* y) {
        if (y == nullptr || y->left == nullptr) return y;
        AVLNode* x = y->left;
        AVLNode* t2 = x->right;

        x->right = y;
        y->left = t2;

        y->height = maxInt(getHeight(y->left), getHeight(y->right)) + 1;
        x->height = maxInt(getHeight(x->left), getHeight(x->right)) + 1;
        return x;
    }

    // Performs a left rotation to fix right-heavy imbalance safely
    AVLNode* rotateLeft(AVLNode* x) {
        if (x == nullptr || x->right == nullptr) return x;
        AVLNode* y = x->right;
        AVLNode* t2 = y->left;

        y->left = x;
        x->right = t2;

        x->height = maxInt(getHeight(x->left), getHeight(x->right)) + 1;
        y->height = maxInt(getHeight(y->left), getHeight(y->right)) + 1;
        return y;
    }

    // Inserts a hospital keyed by available ICU beds and rebalances safely
    AVLNode* insertNode(AVLNode* node, const Hospital& h) {
        if (node == nullptr) {
            return new AVLNode(h);
        }

        if (h.availableIcuBeds < node->data.availableIcuBeds) {
            node->left = insertNode(node->left, h);
        } else if (h.availableIcuBeds > node->data.availableIcuBeds) {
            node->right = insertNode(node->right, h);
        } else {
            if (h.id < node->data.id) {
                node->left = insertNode(node->left, h);
            } else {
                node->right = insertNode(node->right, h);
            }
        }

        node->height = maxInt(getHeight(node->left), getHeight(node->right)) + 1;
        int balance = getBalance(node);

        // Left-Left case
        if (balance > 1 && getBalance(node->left) >= 0) {
            return rotateRight(node);
        }
        // Left-Right case
        if (balance > 1 && getBalance(node->left) < 0) {
            node->left = rotateLeft(node->left);
            return rotateRight(node);
        }
        // Right-Right case
        if (balance < -1 && getBalance(node->right) <= 0) {
            return rotateLeft(node);
        }
        // Right-Left case
        if (balance < -1 && getBalance(node->right) > 0) {
            node->right = rotateRight(node->right);
            return rotateLeft(node);
        }

        return node;
    }

    // Searches recursively for the hospital with the highest available ICU beds
    void findMaxBedsNode(AVLNode* node, Hospital& best, bool& foundAny) const {
        if (node == nullptr) return;
        findMaxBedsNode(node->left, best, foundAny);
        if (node->data.hasAvailableBed()) {
            if (!foundAny || node->data.availableIcuBeds > best.availableIcuBeds) {
                best = node->data;
                foundAny = true;
            }
        }
        findMaxBedsNode(node->right, best, foundAny);
    }

    // Range query helper: collects hospitals with at least minBeds available beds
    // Left subtree only holds beds <= this node, so it is skipped when this node is already too small
    void collectMinBeds(AVLNode* node, int minBeds, Hospital* outArr, int& idx, int maxCount) const {
        if (node == nullptr || idx >= maxCount) return;
        bool nodeQualifies = (node->data.availableIcuBeds >= minBeds);
        if (nodeQualifies) {
            collectMinBeds(node->left, minBeds, outArr, idx, maxCount);
        }
        if (nodeQualifies && idx < maxCount) {
            outArr[idx++] = node->data;
        }
        collectMinBeds(node->right, minBeds, outArr, idx, maxCount);
    }

    // Updates a matching hospital ID in-place
    bool updateBedsNode(AVLNode* node, int hospitalId, int newAvailableBeds) {
        if (node == nullptr) return false;
        if (node->data.id == hospitalId) {
            node->data.availableIcuBeds = newAvailableBeds;
            return true;
        }
        return updateBedsNode(node->left, hospitalId, newAvailableBeds) ||
               updateBedsNode(node->right, hospitalId, newAvailableBeds);
    }

    // Collects all hospitals in-order into a fixed array for UI or rebuilding
    void collectInOrder(AVLNode* node, Hospital* outArr, int& idx, int maxCount) const {
        if (node == nullptr || idx >= maxCount) return;
        collectInOrder(node->left, outArr, idx, maxCount);
        if (idx < maxCount) {
            outArr[idx++] = node->data;
        }
        collectInOrder(node->right, outArr, idx, maxCount);
    }

    // Frees all dynamically allocated AVL nodes post-order
    void destroyTree(AVLNode* node) {
        if (node == nullptr) return;
        destroyTree(node->left);
        destroyTree(node->right);
        delete node;
    }

public:
    // Initializes an empty AVL hospital tree
    AVLTree() : root(nullptr) {}

    // Frees all tree nodes when the AVL tree goes out of scope
    ~AVLTree() {
        destroyTree(root);
    }

    // Inserts a new hospital into the balanced tree
    void insert(const Hospital& h) {
        root = insertNode(root, h);
    }

    // Updates available ICU beds for a hospital ID and rebalances the tree
    bool updateAvailableBeds(int hospitalId, int newAvailableBeds) {
        if (newAvailableBeds < 0) newAvailableBeds = 0;
        Hospital tempList[64];
        int total = 0;
        collectInOrder(root, tempList, total, 64);

        bool updated = false;
        for (int i = 0; i < total; i++) {
            if (tempList[i].id == hospitalId) {
                tempList[i].availableIcuBeds = newAvailableBeds;
                updated = true;
            }
        }
        if (!updated) return false;

        destroyTree(root);
        root = nullptr;
        for (int i = 0; i < total; i++) {
            root = insertNode(root, tempList[i]);
        }
        return true;
    }

    // Retrieves the hospital with the maximum available ICU beds above zero
    bool getBestHospital(Hospital& outHospital) const {
        bool found = false;
        findMaxBedsNode(root, outHospital, found);
        return found;
    }

    // Range query: copies every hospital with at least minBeds free ICU beds into outArr
    // Results come out in ascending bed order. Returns how many were copied
    int getHospitalsWithMinBeds(int minBeds, Hospital* outArr, int maxCount) const {
        int count = 0;
        collectMinBeds(root, minBeds, outArr, count, maxCount);
        return count;
    }

    // Copies hospitals in sorted bed order into outArr and returns count
    int getAllSorted(Hospital* outArr, int maxCount) const {
        int count = 0;
        collectInOrder(root, outArr, count, maxCount);
        return count;
    }
};

#endif // AVL_TREE_H