#include "tinyxml2.h"
#include <iostream>
#include <queue>
#include <unordered_set>
#include <unordered_map>
#include <vector>
#include <string>
#include <algorithm>
#include <stdexcept>

using namespace std;
using namespace tinyxml2;

/**
 * @brief Simple struct representing an arc in the Petri Net.
 */
struct Arc {
    string source;
    string target;
    int weight = 1; // Arc multiplicity (default 1 for PT-nets)
};

/**
 * @brief Simple struct representing a place (node where tokens reside).
 */
struct Place {
    string id;
    string name;
    int tokens = 0; // Initial marking
};

/**
 * @brief Simple struct representing a transition (node that can fire).
 */
struct Transition {
    string id;
    string name;
};

/**
 * @brief The main structure holding the entire Petri Net model.
 */
struct PetriNet {
    unordered_map<string, Place> places;
    unordered_map<string, Transition> transitions;
    vector<Arc> arcs;
};

// --- Utility function prototypes ---

/**
 * @brief Builds the incidence maps (pre- and post-sets) for transitions.
 * @param net The PetriNet to analyze.
 * @return A pair of maps: {preset, postset}.
 * - preset[TID] = list of input places for transition TID
 * - postset[TID] = list of output places for transition TID
 */
pair<unordered_map<string, vector<string>>,
     unordered_map<string, vector<string>>>
build_incidence_maps(const PetriNet &net)
{
    unordered_map<string, vector<string>> preset, postset;
    for (const auto &arc : net.arcs) {
        // Arc: Place -> Transition (consumes token: input to T)
        if (net.places.count(arc.source) && net.transitions.count(arc.target))
            preset[arc.target].push_back(arc.source);
        // Arc: Transition -> Place (produces token: output from T)
        else if (net.transitions.count(arc.source) && net.places.count(arc.target))
            postset[arc.source].push_back(arc.target);
    }
    return {preset, postset};
}

/**
 * @brief Extracts the initial marking M0 from the net structure.
 * @param net The PetriNet model.
 * @return An unordered_map representing the initial marking.
 */
unordered_map<string, int> initial_marking(const PetriNet &net)
{
    unordered_map<string, int> M;
    for (const auto &p : net.places)
        M[p.first] = p.second.tokens;
    return M;
}

/**
 * @brief Checks if a transition is enabled in the current marking (assuming arc weight 1).
 * @param tid The ID of the transition to check.
 * @param marking The current token distribution.
 * @param preset The map of transition presets (input places).
 * @return True if the transition is enabled, false otherwise.
 */
bool is_enabled(const string &tid,
                const unordered_map<string, int> &marking,
                const unordered_map<string, vector<string>> &preset)
{
    // A transition with no input places is always enabled (source transition)
    if (!preset.count(tid)) return true;

    // Check if every input place has at least one token
    for (const auto &p : preset.at(tid)) {
        // NOTE: This assumes all arcs have a weight of 1, as defined in the structs.
        if (marking.at(p) < 1) 
            return false;
    }
    return true;
}

/**
 * @brief Fires an enabled transition and computes the resulting new marking.
 * @param tid The ID of the transition to fire.
 * @param marking The current token distribution.
 * @param preset The map of transition presets (input places).
 * @param postset The map of transition postsets (output places).
 * @return The new token distribution (marking) after firing.
 */
unordered_map<string, int> fire_transition(
    const string &tid,
    const unordered_map<string, int> &marking,
    const unordered_map<string, vector<string>> &preset,
    const unordered_map<string, vector<string>> &postset)
{
    auto new_marking = marking;
    
    // Consume tokens from input places
    if (preset.count(tid))
        for (const auto &p : preset.at(tid))
            new_marking[p] -= 1; // Assuming weight 1

    // Produce tokens to output places
    if (postset.count(tid))
        for (const auto &p : postset.at(tid))
            new_marking[p] += 1; // Assuming weight 1

    return new_marking;
}

/**
 * @brief Converts a marking (token distribution) to a unique string key for set/map storage.
 * @param marking The token distribution map.
 * @param place_order The fixed order of place IDs for consistent key generation.
 * @return A delimited string key (e.g., "1,0,2,").
 */
string marking_to_key(const unordered_map<string, int> &marking,
                        const vector<string> &place_order)
{
    string key;
    for (const auto &p : place_order) {
        key += std::to_string(marking.at(p)) + ",";
    }
    return key;
}

/**
 * @brief Computes all reachable markings from the initial marking M0 using Breadth-First Search (BFS).
 * @param net The PetriNet to analyze.
 * @return A vector of all unique reachable token distributions.
 */
vector<unordered_map<string, int>>
compute_reachable_markings(const PetriNet &net)
{
    cout << "Starting reachability analysis (BFS)..." << endl;
    
    // 1. Build incidence maps
    auto [preset, postset] = build_incidence_maps(net);

    // 2. Determine fixed place order for consistent marking keys
    vector<string> place_order;
    for (const auto &p : net.places) place_order.push_back(p.first);
    // Sort the order to ensure consistency regardless of map iteration
    sort(place_order.begin(), place_order.end());

    // 3. Initialize BFS structures
    unordered_map<string, int> M0 = initial_marking(net);
    unordered_set<string> visited;
    queue<unordered_map<string, int>> queue;
    
    // Initialize with M0
    queue.push(M0);
    visited.insert(marking_to_key(M0, place_order));
    vector<unordered_map<string, int>> reachable;
    reachable.push_back(M0);

    // 4. BFS loop
    while (!queue.empty()) {
        auto M = queue.front();
        queue.pop();

        for (const auto &t : net.transitions) {
            // Check if transition is enabled in the current marking M
            if (is_enabled(t.first, M, preset)) {
                // Fire the transition to get the new marking M_new
                auto M_new = fire_transition(t.first, M, preset, postset);
                string key = marking_to_key(M_new, place_order);

                // Check if M_new has been visited
                if (visited.find(key) == visited.end()) {
                    visited.insert(key);
                    queue.push(M_new);
                    reachable.push_back(M_new);
                }
            }
        }
    }

    return reachable;
}


/**
 * @brief Parses a PNML file into the internal PetriNet structure.
 * @param file_path The path to the PNML file.
 * @return The parsed PetriNet object.
 */
PetriNet parse_pnml(const std::string &file_path)
{
    PetriNet net;
    XMLDocument doc;

    // Load the XML file
    XMLError eResult = doc.LoadFile(file_path.c_str());
    if (eResult != XML_SUCCESS)
        throw std::runtime_error("Error: Could not open PNML file " + file_path);

    // Find <net> element (must be under <pnml>)
    XMLElement *netElem = doc.FirstChildElement("pnml");
    if (netElem) netElem = netElem->FirstChildElement("net");
    
    if (!netElem) 
        throw std::runtime_error("No <net> element found within <pnml>.");

    // FIND THE <page> ELEMENT
    XMLElement *pageElem = netElem->FirstChildElement("page");
    if (!pageElem)
        throw std::runtime_error("No <page> element found within <net>. Cannot parse components.");


    // --- Parse Places (now looking inside <page>) ---
    for (XMLElement *placeElem = pageElem->FirstChildElement("place");
         placeElem != nullptr; placeElem = placeElem->NextSiblingElement("place"))
    {
        Place p;
        const char *id = placeElem->Attribute("id");
        if (!id) continue;
        p.id = id;

        // Get <name><text>
        XMLElement *nameElem = placeElem->FirstChildElement("name");
        if (nameElem && nameElem->FirstChildElement("text"))
            p.name = nameElem->FirstChildElement("text")->GetText();
        else
            p.name = p.id;

        // Get <initialMarking><text>
        XMLElement *initElem = placeElem->FirstChildElement("initialMarking");
        if (initElem && initElem->FirstChildElement("text")) {
            const char* textValue = initElem->FirstChildElement("text")->GetText();
            try {
                if (textValue) p.tokens = std::stoi(textValue);
            } catch (const std::invalid_argument&) {
                // Ignore non-integer initial markings, default to 0
            }
        } else {
            p.tokens = 0;
        }

        net.places[p.id] = p;
    }

    // --- Parse Transitions (now looking inside <page>) ---
    for (XMLElement *transElem = pageElem->FirstChildElement("transition");
         transElem != nullptr; transElem = transElem->NextSiblingElement("transition"))
    {
        Transition t;
        const char *id = transElem->Attribute("id");
        if (!id) continue;
        t.id = id;

        XMLElement *nameElem = transElem->FirstChildElement("name");
        if (nameElem && nameElem->FirstChildElement("text"))
            t.name = nameElem->FirstChildElement("text")->GetText();
        else
            t.name = t.id;

        net.transitions[t.id] = t;
    }

    // --- Parse Arcs (now looking inside <page>) ---
    for (XMLElement *arcElem = pageElem->FirstChildElement("arc");
         arcElem != nullptr; arcElem = arcElem->NextSiblingElement("arc"))
    {
        Arc a;
        const char *src = arcElem->Attribute("source");
        const char *tgt = arcElem->Attribute("target");
        if (!src || !tgt) continue;

        a.source = src;
        a.target = tgt;

        // Note: Arc weight/inscription is currently ignored in is_enabled/fire_transition 
        // logic, which assumes 1. This parsing block keeps the data if needed later.
        XMLElement *inscr = arcElem->FirstChildElement("inscription");
        if (inscr && inscr->FirstChildElement("text")) {
            const char* textValue = inscr->FirstChildElement("text")->GetText();
            try {
                if (textValue) a.weight = std::stoi(textValue);
            } catch (const std::invalid_argument&) {
                // Ignore non-integer arc weights, default to 1
            }
        } else {
            a.weight = 1;
        }

        net.arcs.push_back(a);
    }

    // Consistency Check
    for (const auto &arc : net.arcs) {
        // Check if both ends are defined (one must be a Place and the other a Transition)
        bool source_is_valid = net.places.count(arc.source) || net.transitions.count(arc.source);
        bool target_is_valid = net.places.count(arc.target) || net.transitions.count(arc.target);

        if (!source_is_valid)
            throw std::runtime_error("Invalid arc source ID found: " + arc.source);
        if (!target_is_valid)
            throw std::runtime_error("Invalid arc target ID found: " + arc.target);
    }

    std::cout << "Parsed PNML successfully: "
              << net.places.size() << " places, "
              << net.transitions.size() << " transitions, "
              << net.arcs.size() << " arcs.\n";
    return net;
}


int main() {
    try {
        // --- 1. Parse the PNML file ---
        PetriNet net = parse_pnml("example.pnml");

        std::cout << "\n--- Network Structure ---\n";
        
        std::cout << "Places:\n";
        // Get fixed place order for consistent output
        vector<string> place_order;
        for (auto const& [id, p] : net.places) place_order.push_back(id);
        sort(place_order.begin(), place_order.end());
        
        for (const auto &id : place_order) {
            const auto &p = net.places.at(id);
            std::cout << " - " << id << " (" << p.name << "): initial tokens=" << p.tokens << "\n";
        }

        std::cout << "\nTransitions:\n";
        for (auto &[id, t] : net.transitions)
            std::cout << " - " << id << " (" << t.name << ")\n";

        std::cout << "\nArcs:\n";
        for (auto &a : net.arcs)
            std::cout << " - " << a.source << " -> " << a.target << " (weight=" << a.weight << ")\n";
        
        // --- 2. Compute Reachable Markings ---
        std::cout << "\n=======================================\n";
        std::cout << "--- Reachability Analysis ---\n";
        vector<unordered_map<string, int>> reachable_markings = compute_reachable_markings(net);

        std::cout << "\nAll Reachable Markings (" << reachable_markings.size() << " total):\n";
        
        for (size_t i = 0; i < reachable_markings.size(); ++i) {
            const auto &M = reachable_markings[i];
            cout << "M" << i << ": (";
            for (size_t j = 0; j < place_order.size(); ++j) {
                const string& place_id = place_order[j];
                cout << place_id << "=" << M.at(place_id);
                if (j < place_order.size() - 1) cout << ", ";
            }
            cout << ")\n";
        }


    } catch (const std::exception &e) {
        std::cerr << "\nFATAL ERROR: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}