# Emergency-Dispatch-Project
# Intelligent Healthcare Decision Support and Emergency Dispatch System

## 1. Project Overview

The **Intelligent Healthcare Decision Support and Emergency Dispatch System** is a C++-based application designed to simulate an emergency ambulance dispatch system.

The main purpose of this project is to prioritize patients according to the severity of their medical conditions and dispatch an ambulance to the selected patient. The system also identifies a suitable hospital and uses a road network to determine a route.

The project combines different data structures and algorithms to make emergency dispatch more organized and efficient. It also provides a graphical user interface (GUI) to display the city map, patients, hospitals, ambulance movement, and emergency updates.

## 2. Objectives

- Prioritize patients based on their emergency severity.
- Dispatch ambulances according to patient priority.
- Find routes between patient locations and hospitals.
- Manage hospital information and availability.
- Provide quick patient searching.
- Display ambulance movement and emergency updates through a graphical interface.

## 3. Technologies Used

- **Programming Language:** C++
- **Graphics Library:** SFML (Simple and Fast Multimedia Library)
- **Data Structures:** Max Heap, Graph, AVL Tree, Hash Table, Doubly Linked List
- **File Handling:** C++ file input/output
- **IDE:** Visual Studio / compatible C++ development environment

## 4. Data Structures Used

### 4.1 Max Heap / Priority Queue
Used to manage patients according to their severity scores. Patients with higher emergency priority are selected before patients with lower priority.

### 4.2 Weighted Undirected Graph
Used to represent the city road network. Locations are represented as nodes, while roads are represented as weighted edges. The weights represent road distances or travel costs.

### 4.3 AVL Tree
Used to store and manage hospital information. It is a self-balancing binary search tree that keeps hospital records organized.

### 4.4 Hash Table with Chaining
Used for efficient patient searching and identification using patient IDs. Chaining handles collisions when multiple keys map to the same index.

### 4.5 Doubly Linked List
Used to maintain records that need forward and backward traversal, such as dispatch or history information.

## 5. Main Features

- **Patient Management:** Loads and manages patient information.
- **Emergency Prioritization:** Assigns severity scores based on symptoms and age-related rules.
- **Priority-Based Dispatch:** Selects patients from the priority queue.
- **Hospital Management:** Stores and organizes hospital information.
- **Route Management:** Represents roads and locations using a weighted graph.
- **Ambulance Simulation:** Displays ambulance movement along the selected route.
- **Patient Search:** Allows searching for patients using their IDs.
- **Emergency Alerts:** Displays emergency notifications and status updates.
- **Dispatch History:** Provides access to completed dispatch records.
- **Graphical Interface:** Displays the city map, hospitals, ambulance, and triage information.

## 6. Project Structure

The project is organized into different source files and data files.

| File / Folder | Purpose |
|---|---|
| `main.cpp` | Main application entry point |
| `DataLoader.h` | Loads and processes city and patient data |
| `GuiRenderer.h` | Handles graphical interface and visualization |
| `SimulationEngine.h` | Manages simulation and dispatch operations |
| `Models.h` | Defines project data models |
| `Graph.h` | Implements the weighted road network |
| `MaxHeap.h` | Implements patient priority management |
| `AVLTree.h` | Manages hospital records |
| `HashTable.h` | Supports patient lookup |
| `data/` | Contains city map and patient data files |

*Note: This structure describes the main files used in the project. Your actual folder may contain additional source files.*

## 7. How the System Works

1. The system loads city map information and patient records from data files.
2. Each patient receives a severity score based on predefined medical rules.
3. Patient records are inserted into the Max Heap according to their priority.
4. The system selects the highest-priority patient for dispatch.
5. The road network is represented using a weighted undirected graph.
6. The simulation engine determines the route to the selected hospital.
7. The GUI displays ambulance movement and dispatch status.
8. After reaching the hospital, the dispatch is completed and the system updates its records.

## 8. Graphical User Interface Controls

The application provides keyboard and mouse controls.

| Key / Control | Function |
|---|---|
| `D` | Dispatch the next patient |
| `C` | Complete the current dispatch |
| `F` | Search patient by ID |
| `H` | Show or hide dispatch history |
| `E` / `N` | Trigger an emergency |
| `X` | Trigger a mass casualty event |
| `M` | Mute or unmute siren |
| `R` | Reset automatic camera |
| `+` / `=` | Zoom in |
| `-` | Zoom out |
| Mouse Wheel | Zoom the map |
| Mouse Drag | Move around the map |
| `Esc` | Close the application |

## 9. Requirements

Before running the project, make sure you have:

- A C++ compiler.
- Visual Studio or another compatible C++ IDE.
- SFML library installed and configured.
- Project header and source files.
- Required data files, including `city_map.txt` and `patients.txt`.

## 10. How to Run

1. Open the project in Visual Studio.
2. Make sure SFML is correctly installed and configured.
3. Verify that all required header and source files are included.
4. Ensure the `data` folder contains the required input files.
5. Check that the file paths used by the application are correct.
6. Build the project.
7. Run the generated executable.

## 11. Future Improvements

- Support multiple ambulances.
- Add real-time GPS integration.
- Include live traffic information.
- Improve hospital bed and emergency resource management.
- Add a database for permanent patient records.
- Improve route optimization and dispatch decision-making.
- Introduce more advanced medical decision-support techniques.

## 12. Conclusion

This project demonstrates how data structures and algorithms can be applied to a real-world emergency healthcare scenario. By combining patient prioritization, hospital management, road network representation, and ambulance simulation, the system provides an organized approach to emergency dispatch.

The project also demonstrates the practical use of C++, SFML, file handling, and graphical visualization in developing an interactive decision-support application.
