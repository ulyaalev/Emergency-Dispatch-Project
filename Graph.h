#ifndef GRAPH_H
#define GRAPH_H

#include "Models.h"
#include "DoublyLinkedList.h"

class Graph {
private:
    MapNode* nodes;      // Dynamic array of map intersection and hospital nodes
    RoadEdge** adjList;  // Dynamic array of adjacency list heads for each node
    int nodeCount;       // Current number of nodes stored in the graph
    int capacity;        // Allocated capacity for nodes and adjacency heads

    // Expands node and adjacency arrays when capacity is reached
    void resize() {
        int newCap = capacity * 2;
        MapNode* newNodes = new MapNode[newCap];
        RoadEdge** newAdj = new RoadEdge*[newCap];

        for (int i = 0; i < newCap; i++) {
            newAdj[i] = nullptr;
        }
        for (int i = 0; i < nodeCount; i++) {
            newNodes[i] = nodes[i];
            newAdj[i] = adjList[i];
        }

        delete[] nodes;
        delete[] adjList;
        nodes = newNodes;
        adjList = newAdj;
        capacity = newCap;
    }

    // Returns the array index matching a given node ID, or -1 if missing
    int findIndexById(int nodeId) const {
        for (int i = 0; i < nodeCount; i++) {
            if (nodes[i].id == nodeId) return i;
        }
        return -1;
    }

    // Adds a directed road edge from uIdx to vIdx with given travel weight
    void addDirectedEdge(int uIdx, int vIdx, float weight) {
        int vId = nodes[vIdx].id;
        adjList[uIdx] = new RoadEdge(vId, weight, adjList[uIdx]);
    }

public:
    // Allocates initial arrays for nodes and adjacency lists
    Graph(int cap = 32) : nodeCount(0), capacity(cap > 0 ? cap : 32) {
        nodes = new MapNode[capacity];
        adjList = new RoadEdge*[capacity];
        for (int i = 0; i < capacity; i++) {
            adjList[i] = nullptr;
        }
    }

    // Frees all dynamically allocated road edges and node arrays
    ~Graph() {
        for (int i = 0; i < capacity; i++) {
            RoadEdge* curr = adjList[i];
            while (curr != nullptr) {
                RoadEdge* nxt = curr->next;
                delete curr;
                curr = nxt;
            }
        }
        delete[] nodes;
        delete[] adjList;
    }

    // Returns total number of nodes currently in the city graph
    int getNodeCount() const {
        return nodeCount;
    }

    // Returns the array index of a node ID (or -1), used to read distance arrays
    int getNodeIndex(int nodeId) const {
        return findIndexById(nodeId);
    }

    // Adds a new intersection or hospital node to the graph
    bool addNode(const MapNode& node) {
        if (findIndexById(node.id) != -1) return false;
        if (nodeCount == capacity) {
            resize();
        }
        nodes[nodeCount] = node;
        adjList[nodeCount] = nullptr;
        nodeCount++;
        return true;
    }

    // Adds an undirected weighted road between two existing node IDs
    bool addRoad(int fromId, int toId, float weight) {
        if (weight <= 0.f) return false;
        int u = findIndexById(fromId);
        int v = findIndexById(toId);
        if (u == -1 || v == -1 || u == v) return false;

        addDirectedEdge(u, v, weight);
        addDirectedEdge(v, u, weight);
        return true;
    }

    // Retrieves a copy of a map node by its index in [0, nodeCount)
    bool getNodeAt(int index, MapNode& outNode) const {
        if (index < 0 || index >= nodeCount) return false;
        outNode = nodes[index];
        return true;
    }

    // Retrieves a copy of a map node by its unique ID
    bool getNodeById(int nodeId, MapNode& outNode) const {
        int idx = findIndexById(nodeId);
        if (idx == -1) return false;
        outNode = nodes[idx];
        return true;
    }

    // Returns the head pointer of the adjacency list for a given node index
    RoadEdge* getAdjacencyHead(int index) const {
        if (index < 0 || index >= nodeCount) return nullptr;
        return adjList[index];
    }

    // Clears highlight flags across all road edges in the graph
    void clearHighlights() {
        for (int i = 0; i < nodeCount; i++) {
            RoadEdge* curr = adjList[i];
            while (curr != nullptr) {
                curr->isHighlighted = false;
                curr = curr->next;
            }
        }
    }

    // Marks road edges along a computed waypoint list as highlighted
    void highlightPath(DoublyLinkedList& pathNodes) {
        clearHighlights();
        int n = pathNodes.size();
        for (int i = 0; i + 1 < n; i++) {
            int aId = pathNodes.getAt(i);
            int bId = pathNodes.getAt(i + 1);
            int idxA = findIndexById(aId);
            int idxB = findIndexById(bId);
            if (idxA == -1 || idxB == -1) continue;

            RoadEdge* edgeA = adjList[idxA];
            while (edgeA != nullptr) {
                if (edgeA->toNodeId == bId) edgeA->isHighlighted = true;
                edgeA = edgeA->next;
            }
            RoadEdge* edgeB = adjList[idxB];
            while (edgeB != nullptr) {
                if (edgeB->toNodeId == aId) edgeB->isHighlighted = true;
                edgeB = edgeB->next;
            }
        }
    }

    // Runs Dijkstra once from startNodeId and fills outDist[i] with the shortest distance
    // to the node at index i (1e30 means unreachable). outDist must hold at least nodeCount floats
    bool computeDistancesFrom(int startNodeId, float* outDist, int maxCount) const {
        int startIdx = findIndexById(startNodeId);
        if (startIdx == -1 || nodeCount == 0 || outDist == nullptr || maxCount < nodeCount) {
            return false;
        }

        const float INF = 1e30f;
        bool* visited = new bool[nodeCount];
        for (int i = 0; i < nodeCount; i++) {
            outDist[i] = INF;
            visited[i] = false;
        }
        outDist[startIdx] = 0.f;

        for (int step = 0; step < nodeCount; step++) {
            int u = -1;
            float bestDist = INF;
            for (int i = 0; i < nodeCount; i++) {
                if (!visited[i] && outDist[i] < bestDist) {
                    bestDist = outDist[i];
                    u = i;
                }
            }
            if (u == -1 || bestDist >= INF) break;
            visited[u] = true;

            RoadEdge* edge = adjList[u];
            while (edge != nullptr) {
                int v = findIndexById(edge->toNodeId);
                if (v != -1 && !visited[v] && outDist[u] + edge->weight < outDist[v]) {
                    outDist[v] = outDist[u] + edge->weight;
                }
                edge = edge->next;
            }
        }

        delete[] visited;
        return true;
    }

    // Computes shortest path from startNodeId to goalNodeId using Dijkstra's algorithm
    bool findShortestPath(int startNodeId, int goalNodeId, DoublyLinkedList& outPath, float& outTotalCost) const {
        outPath.clear();
        outTotalCost = 0.f;

        int startIdx = findIndexById(startNodeId);
        int goalIdx = findIndexById(goalNodeId);
        if (startIdx == -1 || goalIdx == -1 || nodeCount == 0) return false;

        const float INF = 1e30f;
        float* dist = new float[nodeCount];
        int* parent = new int[nodeCount];
        bool* visited = new bool[nodeCount];

        for (int i = 0; i < nodeCount; i++) {
            dist[i] = INF;
            parent[i] = -1;
            visited[i] = false;
        }
        dist[startIdx] = 0.f;

        for (int step = 0; step < nodeCount; step++) {
            int u = -1;
            float bestDist = INF;
            for (int i = 0; i < nodeCount; i++) {
                if (!visited[i] && dist[i] < bestDist) {
                    bestDist = dist[i];
                    u = i;
                }
            }
            if (u == -1 || bestDist >= INF) break;
            visited[u] = true;
            if (u == goalIdx) break;

            RoadEdge* edge = adjList[u];
            while (edge != nullptr) {
                int v = findIndexById(edge->toNodeId);
                if (v != -1 && !visited[v] && dist[u] + edge->weight < dist[v]) {
                    dist[v] = dist[u] + edge->weight;
                    parent[v] = u;
                }
                edge = edge->next;
            }
        }

        bool reachable = (dist[goalIdx] < INF);
        if (reachable) {
            outTotalCost = dist[goalIdx];
            int chain[128];
            int len = 0;
            int curr = goalIdx;
            while (curr != -1 && len < 128) {
                chain[len++] = nodes[curr].id;
                curr = parent[curr];
            }
            for (int i = len - 1; i >= 0; i--) {
                outPath.pushBack(chain[i]);
            }
        }

        delete[] dist;
        delete[] parent;
        delete[] visited;
        return reachable;
    }
};

#endif // GRAPH_H