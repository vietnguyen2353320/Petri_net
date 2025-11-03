from dataclasses import dataclass, field
from typing import Dict, List
import xml.etree.ElementTree as ET
from typing import Tuple
from collections import defaultdict
from collections import deque

@dataclass
class Place:
    id: str
    name: str = ""
    tokens: int = 0   # initial marking

@dataclass
class Transition:
    id: str
    name: str = ""

@dataclass
class Arc:
    source: str
    target: str
    weight: int = 1

@dataclass
class PetriNet:
    places: Dict[str, Place] = field(default_factory=dict)
    transitions: Dict[str, Transition] = field(default_factory=dict)
    arcs: List[Arc] = field(default_factory=list)

def parse_pnml(file_path: str) -> PetriNet:
    tree = ET.parse(file_path)
    root = tree.getroot()
    net = PetriNet()

    net_elem = root.find(".//net")
    if net_elem is None:
        raise ValueError("No <net> element found in PNML.")

    # --- Places ---
    for place in net_elem.findall(".//place"):
        pid = place.get("id")
        name_node = place.find("./name/text")
        name = name_node.text if name_node is not None else pid

        tokens_node = place.find("./initialMarking/text")
        tokens = int(tokens_node.text.strip()) if tokens_node is not None else 0

        net.places[pid] = Place(id=pid, name=name, tokens=tokens)

    # --- Transitions ---
    for trans in net_elem.findall(".//transition"):
        tid = trans.get("id")
        name_node = trans.find("./name/text")
        name = name_node.text if name_node is not None else tid
        net.transitions[tid] = Transition(id=tid, name=name)

    # --- Arcs ---
    for arc in net_elem.findall(".//arc"):
        src = arc.get("source")
        tgt = arc.get("target")
        weight_node = arc.find("./inscription/text")
        weight = int(weight_node.text.strip()) if weight_node is not None else 1
        net.arcs.append(Arc(source=src, target=tgt, weight=weight))

    # --- Consistency check ---
    for arc in net.arcs:
        if arc.source not in net.places and arc.source not in net.transitions:
            raise ValueError(f"Invalid arc source: {arc.source}")
        if arc.target not in net.places and arc.target not in net.transitions:
            raise ValueError(f"Invalid arc target: {arc.target}")

    print(f"Parsed PNML successfully: {len(net.places)} places, {len(net.transitions)} transitions, {len(net.arcs)} arcs.")
    return net


def build_incidence_maps(net):
    preset = defaultdict(list)
    postset = defaultdict(list)

    for arc in net.arcs:
        if arc.source in net.places and arc.target in net.transitions:
            preset[arc.target].append(arc.source)
        elif arc.source in net.transitions and arc.target in net.places:
            postset[arc.source].append(arc.target)

    return preset, postset

def initial_marking(net):
    return {pid: p.tokens for pid, p in net.places.items()}

def marking_to_tuple(marking, place_order):
    return tuple(marking[p] for p in place_order)

def is_enabled(tid, marking, preset):
    for p in preset[tid]:
        if marking[p] == 0:
            return False
    return True

def fire_transition(tid, marking, preset, postset):
    new_marking = marking.copy()
    # consume tokens
    for p in preset[tid]:
        new_marking[p] -= 1
    # produce tokens
    for p in postset[tid]:
        new_marking[p] += 1
    return new_marking

def compute_reachable_markings(net):
    preset, postset = build_incidence_maps(net)
    place_order = list(net.places.keys())

    """
    `M0`: the initial marking (from initialMarking in PNML).
    `queue`: holds markings we still need to explore.
    `visited`: stores markings we’ve already seen, so we don’t process duplicates.
    `reachable`: list of all discovered markings
    """
    M0 = initial_marking(net)
    visited = set()
    queue = deque([M0])
    visited.add(marking_to_tuple(M0, place_order))

    reachable = [M0]

    """
    1. Pop a marking M from the queue (FIFO order → breadth-first).
        → This means we’re visiting states level by level.
    2. For each transition t:
        - Check if it’s enabled in M:
            - For 1-safe nets, that means every input place of t has ≥ 1 token.
        - If enabled:
            - Fire the transition → generate a new marking M_new.
    3. Avoid duplicates:
        - Convert M_new to a tuple key (since dictionaries aren’t hashable).
        - If it hasn’t been seen before:
            - Mark it as visited.
            - Add it to the queue for later expansion.
            - Record it in reachable.
    4. Repeat until the queue is empty → all reachable markings discovered.
    """
    while queue:
        M = queue.popleft()
        for t in net.transitions:
            if is_enabled(t, M, preset):
                M_new = fire_transition(t, M, preset, postset)
                key = marking_to_tuple(M_new, place_order)
                if key not in visited:
                    visited.add(key)
                    queue.append(M_new)
                    reachable.append(M_new)

    print(f"Total reachable markings: {len(reachable)}")
    return reachable

if __name__ == "__main__":
    net = parse_pnml("example.pnml")
    print("\nPlaces:", net.places)
    print("Transitions:", net.transitions)
    print("Arcs:", net.arcs)
