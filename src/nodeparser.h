/**
 * @file nodeparser.h
 * @brief Liest die GenICam-XML in das Datenmodell der NodeMap ein.
 */
#pragma once

#include "nodemap.h"

namespace gtwlib {

/**
 * @brief Liest die XML in das Datenmodell ein.
 *
 * Fehler in einzelnen Knoten landen in Node::problem, der Rest bleibt nutzbar.
 *
 * @param xml   Die XML
 * @param nodes Die Knoten, auch solche, die nur als Verweis vorkommen
 * @param names Nummer jedes Knotens über seinen Namen
 * @throws Failure mit #GTW_ERR_INVALID_DATA, wenn die XML als Ganzes unbrauchbar ist
 */
void parseNodes(const std::string& xml, std::vector<Node>& nodes, std::unordered_map<std::string, int>& names);

}
