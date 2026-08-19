#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <unordered_map>
#include <queue>
#include <algorithm>
#include <iomanip>
#include <limits>
#include <cmath>

using namespace std;

// ============================================================
// DATA STRUCTURES
// ============================================================

struct Location {
    int id;
    string name;
    string category;
};

struct Edge {
    int to;
    double distance;
};

// ============================================================
// FUNCTION: Load Locations
// ============================================================

bool loadLocations(
    const string& filename,
    unordered_map<int, Location>& locations
) {
    ifstream file(filename);

    if (!file.is_open()) {
        cout << "ERROR: Could not open "
             << filename << "\n";
        return false;
    }

    string line;

    while (getline(file, line)) {

        if (line.empty() || line[0] == '#')
            continue;

        stringstream ss(line);

        string idStr;
        string name;
        string category;

        getline(ss, idStr, '|');
        getline(ss, name, '|');
        getline(ss, category, '|');

        if (idStr.empty() ||
            name.empty() ||
            category.empty()) {
            continue;
        }

        try {
            int id = stoi(idStr);

            locations[id] = {
                id,
                name,
                category
            };
        }
        catch (...) {
            continue;
        }
    }

    file.close();

    return true;
}

// ============================================================
// FUNCTION: Load Weighted Edges
// Format:
// source_id|destination_id|distance_m
// ============================================================

bool loadEdges(
    const string& filename,
    const unordered_map<int, Location>& locations,
    unordered_map<int, vector<Edge>>& graph
) {
    ifstream file(filename);

    if (!file.is_open()) {
        cout << "ERROR: Could not open "
             << filename << "\n";
        return false;
    }

    string line;

    int validEdges = 0;

    while (getline(file, line)) {

        if (line.empty() || line[0] == '#')
            continue;

        stringstream ss(line);

        string aStr;
        string bStr;
        string distanceStr;

        getline(ss, aStr, '|');
        getline(ss, bStr, '|');
        getline(ss, distanceStr, '|');

        if (aStr.empty() ||
            bStr.empty() ||
            distanceStr.empty()) {
            continue;
        }

        try {

            int a = stoi(aStr);
            int b = stoi(bStr);

            double distance =
                stod(distanceStr);

            // Ignore nodes that are not present
            // in locations.txt.
            if (!locations.count(a) ||
                !locations.count(b)) {
                continue;
            }

            // Ignore invalid distances.
            if (distance <= 0 ||
                !isfinite(distance)) {
                continue;
            }

            // UNDIRECTED GRAPH
            graph[a].push_back({
                b,
                distance
            });

            graph[b].push_back({
                a,
                distance
            });

            validEdges++;
        }
        catch (...) {
            continue;
        }
    }

    file.close();

    cout << "Loaded "
         << validEdges
         << " weighted edges.\n";

    return true;
}

// ============================================================
// FUNCTION: Display Categories
// ============================================================

vector<string> getCategories(
    const unordered_map<int, Location>& locations
) {
    vector<string> categories;

    for (const auto& item : locations) {

        const string& category =
            item.second.category;

        if (find(
                categories.begin(),
                categories.end(),
                category
            ) == categories.end()) {

            categories.push_back(category);
        }
    }

    sort(
        categories.begin(),
        categories.end()
    );

    return categories;
}

// ============================================================
// FUNCTION: Get Locations From Category
// ============================================================

vector<int> getLocationsByCategory(
    const string& category,
    const unordered_map<int, Location>& locations
) {
    vector<int> result;

    for (const auto& item : locations) {

        if (item.second.category == category) {
            result.push_back(item.first);
        }
    }

    sort(
        result.begin(),
        result.end()
    );

    return result;
}

// ============================================================
// FUNCTION: Display Categories
// ============================================================

int chooseCategory(
    const vector<string>& categories,
    const string& title
) {
    cout << "\n";
    cout << "========================================\n";
    cout << title << "\n";
    cout << "========================================\n\n";

    for (int i = 0;
         i < static_cast<int>(categories.size());
         i++) {

        cout << setw(2)
             << i + 1
             << ". "
             << categories[i]
             << "\n";
    }

    cout << "\nEnter choice: ";

    int choice;
    cin >> choice;

    if (choice < 1 ||
        choice > static_cast<int>(categories.size())) {

        return -1;
    }

    return choice - 1;
}

// ============================================================
// FUNCTION: Choose Location
// ============================================================

int chooseLocation(
    const vector<int>& nodeIds,
    const unordered_map<int, Location>& locations,
    const string& title
) {
    cout << "\n";
    cout << "========================================\n";
    cout << title << "\n";
    cout << "========================================\n\n";

    for (int i = 0;
         i < static_cast<int>(nodeIds.size());
         i++) {

        int id = nodeIds[i];

        cout << setw(2)
             << i + 1
             << ". "
             << locations.at(id).name
             << " [ID: "
             << id
             << "]\n";
    }

    cout << "\nEnter choice: ";

    int choice;
    cin >> choice;

    if (choice < 1 ||
        choice > static_cast<int>(nodeIds.size())) {

        return -1;
    }

    return nodeIds[choice - 1];
}

// ============================================================
// DIJKSTRA
// ============================================================

bool dijkstra(
    int start,
    int destination,
    const unordered_map<int, vector<Edge>>& graph,
    unordered_map<int, double>& distances,
    unordered_map<int, int>& parent
) {
    const double INF =
        numeric_limits<double>::infinity();

    using State =
        pair<double, int>;

    priority_queue<
        State,
        vector<State>,
        greater<State>
    > pq;

    distances.clear();
    parent.clear();

    distances[start] = 0.0;
    parent[start] = -1;

    pq.push({
        0.0,
        start
    });

    while (!pq.empty()) {

        auto [currentDistance, current] =
            pq.top();

        pq.pop();

        // Ignore outdated queue entry.
        if (currentDistance >
            distances[current]) {
            continue;
        }

        if (current == destination) {
            break;
        }

        auto it = graph.find(current);

        if (it == graph.end())
            continue;

        for (const Edge& edge : it->second) {

            int next = edge.to;

            double newDistance =
                currentDistance +
                edge.distance;

            if (!distances.count(next) ||
                newDistance < distances[next]) {

                distances[next] =
                    newDistance;

                parent[next] =
                    current;

                pq.push({
                    newDistance,
                    next
                });
            }
        }
    }

    return distances.count(destination) > 0;
}

// ============================================================
// FUNCTION: Reconstruct Path
// ============================================================

vector<int> reconstructPath(
    int start,
    int destination,
    const unordered_map<int, int>& parent
) {
    vector<int> path;

    int current = destination;

    while (current != -1) {

        path.push_back(current);

        if (current == start)
            break;

        auto it =
            parent.find(current);

        if (it == parent.end()) {
            path.clear();
            return path;
        }

        current = it->second;
    }

    reverse(
        path.begin(),
        path.end()
    );

    if (path.empty() ||
        path.front() != start) {

        path.clear();
    }

    return path;
}

// ============================================================
// FUNCTION: Display Route
// ============================================================

void displayRoute(
    const vector<int>& path,
    double totalDistance,
    const unordered_map<int, Location>& locations
) {
    cout << "\n";
    cout << "========================================\n";
    cout << "             SHORTEST ROUTE\n";
    cout << "========================================\n\n";

    cout << "START:\n";
    cout << locations.at(path.front()).name;
    cout << "\n\n";

    cout << "DESTINATION:\n";
    cout << locations.at(path.back()).name;
    cout << "\n\n";

    cout << "ROUTE:\n\n";

    for (size_t i = 0;
         i < path.size();
         i++) {

        cout << locations.at(path[i]).name;

        if (i + 1 < path.size()) {
            cout << "\n";
            cout << "        |\n";
            cout << "        v\n";
        }
    }

    cout << "\n\n";

    cout << "----------------------------------------\n";

    cout << fixed
         << setprecision(2);

    cout << "Total Distance : "
         << totalDistance
         << " m\n";

    cout << "                 "
         << totalDistance / 1000.0
         << " km\n";

    cout << "Nodes in Route : "
         << path.size()
         << "\n";

    cout << "----------------------------------------\n";
}

// ============================================================
// MAIN
// ============================================================

int main() {

    // --------------------------------------------------------
    // FILE PATHS
    // --------------------------------------------------------

    const string locationFile =
        "data/locations.txt";

    const string edgeFile =
        "data/edges.txt";

    // --------------------------------------------------------
    // LOAD LOCATIONS
    // --------------------------------------------------------

    unordered_map<int, Location> locations;

    if (!loadLocations(
            locationFile,
            locations)) {

        return 1;
    }

    cout << "Loaded "
         << locations.size()
         << " locations.\n";

    // --------------------------------------------------------
    // LOAD WEIGHTED GRAPH
    // --------------------------------------------------------

    unordered_map<int, vector<Edge>> graph;

    if (!loadEdges(
            edgeFile,
            locations,
            graph)) {

        return 1;
    }

    // --------------------------------------------------------
    // GET CATEGORIES
    // --------------------------------------------------------

    vector<string> categories =
        getCategories(locations);

    // --------------------------------------------------------
    // MAIN SEARCH LOOP
    // --------------------------------------------------------

    while (true) {

        cout << "\n";
        cout << "========================================\n";
        cout << "          IITM CAMPUS NAVIGATOR\n";
        cout << "========================================\n";

        // ----------------------------------------------------
        // START CATEGORY
        // ----------------------------------------------------

        int startCategoryIndex =
            chooseCategory(
                categories,
                "SELECT START CATEGORY"
            );

        if (startCategoryIndex == -1) {

            cout << "\nInvalid category.\n";
            continue;
        }

        string startCategory =
            categories[startCategoryIndex];

        // ----------------------------------------------------
        // START LOCATION
        // ----------------------------------------------------

        vector<int> startLocations =
            getLocationsByCategory(
                startCategory,
                locations
            );

        if (startLocations.empty()) {

            cout << "\nNo locations found.\n";
            continue;
        }

        int start =
            chooseLocation(
                startLocations,
                locations,
                "SELECT START LOCATION"
            );

        if (start == -1) {

            cout << "\nInvalid location.\n";
            continue;
        }

        // ----------------------------------------------------
        // DESTINATION CATEGORY
        // ----------------------------------------------------

        int destinationCategoryIndex =
            chooseCategory(
                categories,
                "SELECT DESTINATION CATEGORY"
            );

        if (destinationCategoryIndex == -1) {

            cout << "\nInvalid category.\n";
            continue;
        }

        string destinationCategory =
            categories[
                destinationCategoryIndex
            ];

        // ----------------------------------------------------
        // DESTINATION LOCATION
        // ----------------------------------------------------

        vector<int> destinationLocations =
            getLocationsByCategory(
                destinationCategory,
                locations
            );

        if (destinationLocations.empty()) {

            cout << "\nNo locations found.\n";
            continue;
        }

        int destination =
            chooseLocation(
                destinationLocations,
                locations,
                "SELECT DESTINATION LOCATION"
            );

        if (destination == -1) {

            cout << "\nInvalid location.\n";
            continue;
        }

        // ----------------------------------------------------
        // SAME START AND DESTINATION
        // ----------------------------------------------------

        if (start == destination) {

            cout << "\n";
            cout << "You selected the same location "
                 << "as start and destination.\n";

            cout << "Distance = 0 m\n";

        }
        else {

            // ------------------------------------------------
            // DIJKSTRA
            // ------------------------------------------------

            unordered_map<int, double> distances;
            unordered_map<int, int> parent;

            bool found =
                dijkstra(
                    start,
                    destination,
                    graph,
                    distances,
                    parent
                );

            if (!found) {

                cout << "\n";
                cout << "========================================\n";
                cout << "             NO ROUTE FOUND\n";
                cout << "========================================\n\n";

                cout << "There is no connected route between:\n\n";

                cout << locations.at(start).name
                     << "\n";
                cout << "       and\n";
                cout << locations.at(destination).name
                     << "\n";
            }
            else {

                // --------------------------------------------
                // RECONSTRUCT PATH
                // --------------------------------------------

                vector<int> path =
                    reconstructPath(
                        start,
                        destination,
                        parent
                    );

                if (path.empty()) {

                    cout << "\nERROR: Could not reconstruct route.\n";
                }
                else {

                    // ----------------------------------------
                    // DISPLAY RESULT
                    // ----------------------------------------

                    displayRoute(
                        path,
                        distances[destination],
                        locations
                    );
                }
            }
        }

        // ----------------------------------------------------
        // SEARCH AGAIN / EXIT
        // ----------------------------------------------------

        cout << "\n";
        cout << "========================================\n";
        cout << "What would you like to do?\n";
        cout << "========================================\n\n";

        cout << "1. Search another route\n";
        cout << "2. Exit\n";

        cout << "\nEnter choice: ";

        int choice;
        cin >> choice;

        if (choice == 2) {

            cout << "\n";
            cout << "Thank you for using "
                 << "IITM Campus Navigator!\n";

            cout << "Exiting...\n";

            break;
        }

        if (choice != 1) {

            cout << "\nInvalid choice. "
                 << "Starting a new search.\n";
        }
    }

    return 0;
}