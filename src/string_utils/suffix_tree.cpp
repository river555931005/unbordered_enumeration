#include "suffix_tree.h"
#include "sa_construction.h"
#include <iostream>

struct Node {
    std::map<char, Node*> links;
    Node *suffix_link = nullptr, *parent = nullptr;
    int start, end; // [start, end)
    int depth = 0; // sum of edge length from root to this internal node
    bool is_leaf;
    Node() : is_leaf(false) {};
    Node(Node *parent, int start, int end, bool is_leaf) : 
        parent(parent), start(start), end(end), is_leaf(is_leaf) {};

    int get_length(int i) {
        if (is_leaf) { return i - start + 1; }
        else { return end - start + 1; }
    }
};

 // each two adjacent numbers in s_vector represent (start, end]
 // each number in i_vector represent the idx of the preceding occurrences, or -1 for the new character
void ST_parsing(const std::string &text, std::vector<int> &s_vector, std::vector<int> &i_vector) {
    int n = text.size();
    s_vector.assign({-1});
    i_vector.assign({-1});
    
    Node *root = new Node();
    root->suffix_link = root;
    root->start = 0;
    root->depth = 0;
    Node *activeNode = root, *lastNode = root;
    int activeLen = 0, remaining = 0;
    char activeEdge = 0;
    int i = 0; // global_end
    Node *sNode = root; // for the s-factorization
    int sStart = 0, sEnd = 0;

    bool endPhase = false;
    auto addString = [&](Node *node, int start, int end, bool &isInsert) { // [start, end]
        endPhase = true;
        bool endJump = false;
        while (!endJump && (end - start != 0)) {
            char c = text[start];
            Node *child = node->links[c];
            if (end - start >= child->get_length(i)) {
                start += child->get_length(i);
                node = child;
                c = text[start];
            } else {
                endJump = true;
            }
        }
        activeNode = node;
        activeLen = end - start;
        if (end - start == 0) { // stop at node
            char c = text[start];
            if (node->links.count(c) == 0) {
                // std::cout << "a\n";
                node->links[c] = new Node(node, start, 0, true);
                remaining--;
                endPhase = false;
                isInsert = true;
                if (lastNode != root) { lastNode->suffix_link = activeNode; }
                lastNode = activeNode;
                if (activeNode == root && activeLen > 0) { activeLen--; }
                if (node->suffix_link) { activeNode = node->suffix_link; }
                else {
                    activeNode = root;
                    activeLen = remaining - 1;
                }
            } else if (1 + end - start == node->links[c]->get_length(i) && node->links[c]->is_leaf) {
                // std::cout << "b\n";
                remaining--;
                endPhase = false;
                isInsert = true;
                if (activeNode == root && activeLen > 0) { activeLen--; }
                if (node->suffix_link) { activeNode = node->suffix_link; }
                else {
                    activeNode = root;
                    activeLen = remaining - 1;
                }
            } else {
                // std::cout << "c\n";
                activeLen = end - start + 1;
            }
        } else { // stop at the middle of an edge
            char c = text[end], edge_c = text[node->links[text[start]]->start + end - start];
            if (edge_c != c) {
                // std::cout << "d\n";
                Node *original_node = node->links[text[start]];
                Node *split_node = new Node(node, original_node->start, original_node->start + end - start - 1, false);
                node->links[text[start]] = split_node;
                split_node->links[c] = new Node(split_node, end, end, true);
                split_node->links[edge_c] = original_node;
                split_node->depth = node->depth + split_node->get_length(i);
                original_node->parent = split_node;
                original_node->start = original_node->start + end - start;
                if (lastNode != root) { lastNode->suffix_link = split_node; }
                lastNode = split_node;
                remaining--;
                endPhase = false;
                isInsert = true;
                if (activeNode == root && activeLen > 0) { activeLen--; }
                if (node->suffix_link) { activeNode = node->suffix_link; }
                else {
                    activeNode = root;
                    activeLen = remaining - 1;
                }
            } else if (1 + end - start == node->links[text[start]]->get_length(i) && node->links[text[start]]->is_leaf) {
                // std::cout << "e\n";
                remaining--;
                endPhase = false;
                isInsert = true;
                if (activeNode == root && activeLen > 0) { activeLen--; }
                if (node->suffix_link) { activeNode = node->suffix_link; }
                else {
                    activeNode = root;
                    activeLen = remaining - 1;
                }
            } else {
                // std::cout << "f\n";
                activeLen = end - start + 1;
            }
        }
    };

    for (; i < n; i++) {
        sEnd = i;
        // std::cout << "[id]: " << i << "\n";
        // std::cout << "[sStart, sEnd]: " << sStart << ", " << sEnd << "\n";
        while (sNode->links.count(text[sStart]) > 0 && sEnd - sStart >= sNode->links[text[sStart]]->get_length(i)) {
            sNode = sNode->links[text[sStart]];
            sStart += sNode->get_length(i);
        }
        // std::cout << "[sStart, sEnd]: " << sStart << ", " << sEnd << "\n";
        // std::cout << "[sNode->links.count(text[sStart])]: " << sNode->links.count(text[sStart]) << "\n";
        // if (sNode->links.count(text[sStart]))
        //     std::cout << "[text[sNode->links[text[sStart]]->start + sEnd - sStart]]: " << text[sNode->links[text[sStart]]->start + sEnd - sStart] << "\n";
        if (sNode->links.count(text[sStart]) == 0 || text[sNode->links[text[sStart]]->start + sEnd - sStart] != text[i]) { // suffix not found
            // std::cout << "a\n";
            // if (sNode == root && sStart == sEnd) {  // new Char
            //     std::cout << "a\n";
            //     s_vector.push_back(i); 
            //     i_vector.push_back(-1);
            //     sStart = i + 1;
            // } else {
            if (sNode != root || sStart < sEnd) {
                // std::cout << "b\n";
                s_vector.push_back(i-1);
                if (sNode->links.count(text[sStart]) == 0) {
                    i_vector.push_back(sNode->start - sNode->parent->depth);
                } else {
                    i_vector.push_back(sNode->links[text[sStart]]->start - sNode->depth);
                }
                sStart = i;
            }
            sNode = root;
            if (sNode->links.count(text[sStart]) == 0) { // new Char
                // std::cout << "c\n";
                s_vector.push_back(i); 
                i_vector.push_back(-1);
                sStart = i + 1;
            }
        }
        remaining++;
        endPhase = false;
        lastNode = root;
        bool isInsert = false, newChar = (activeLen == 0);
        while (remaining > 0 && !endPhase) {
            addString(activeNode, i - activeLen, i, isInsert);
        };
    }

    if (n > 1 && sStart != i) { // for no '$' appended to the string
        s_vector.push_back(n-1);
        i_vector.push_back(sNode->links[text[sStart]]->start - sNode->depth);
    }
}

// void SA_parsing(const std::string &text, std::vector<int> &s_vector, std::vector<int> &i_vector) {
//     std::vector<int> sa, lcp;
//     sa = suffix_array(text);
//     lcp = lcp_kasai(text, sa);

//     std::cout << "[sa]: ";
//     for (int i = 0; i < sa.size(); i++) std::cout << sa[i] << " ";
//     std::cout << "\n";

//     std::cout << "[lcp]: ";
//     for (int i = 0; i < lcp.size(); i++) std::cout << lcp[i] << " ";
//     std::cout << "\n";
// }