#include "suffix_tree.h"

#include <chrono>
#include <map>
#include <memory>
#include <stack>
#include <vector>

namespace {

struct Node {
    std::map<char, Node *> links;
    Node *suffix_link = nullptr, *parent = nullptr;
    int start = 0;
    int end = 0;   // [start, end)
    int depth = 0; // sum of edge length from root to this internal node
    bool is_leaf = false;
    Node() = default;
    Node(Node *parent, int start, int end, bool is_leaf)
        : parent(parent), start(start), end(end), is_leaf(is_leaf) {}

    int get_length(int i) const {
        if (is_leaf) {
            return i - start + 1;
        }
        return end - start + 1;
    }
};

} // namespace

// each two adjacent numbers in s_vector represent (start, end]
// each number in i_vector represent the idx of the preceding occurrences, or -1 for the new
// character
void ST_parsing(const std::string &text, std::vector<int> &s_vector, std::vector<int> &i_vector) {
    const int n = static_cast<int>(text.size());
    s_vector.assign({-1});
    i_vector.assign({-1});

    std::vector<std::unique_ptr<Node>> nodes;
    const auto make_node = [&nodes](Node *parent = nullptr, int start = 0, int end = 0,
                                    bool is_leaf = false) {
        nodes.push_back(std::make_unique<Node>(parent, start, end, is_leaf));
        return nodes.back().get();
    };

    Node *root = make_node();
    root->suffix_link = root;
    root->start = 0;
    root->depth = 0;
    Node *activeNode = root, *lastNode = root;
    int activeLen = 0, remaining = 0;
    int i = 0;          // global_end
    Node *sNode = root; // for the s-factorization
    int sStart = 0, sEnd = 0;

    bool endPhase = false;
    auto addString = [&](Node *node, int start, int end) { // [start, end]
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
                node->links[c] = make_node(node, start, 0, true);
                remaining--;
                endPhase = false;
                if (lastNode != root) {
                    lastNode->suffix_link = activeNode;
                }
                lastNode = activeNode;
                if (activeNode == root && activeLen > 0) {
                    activeLen--;
                }
                if (node->suffix_link) {
                    activeNode = node->suffix_link;
                } else {
                    activeNode = root;
                    activeLen = remaining - 1;
                }
            } else if (1 + end - start == node->links[c]->get_length(i) &&
                       node->links[c]->is_leaf) {
                remaining--;
                endPhase = false;
                if (activeNode == root && activeLen > 0) {
                    activeLen--;
                }
                if (node->suffix_link) {
                    activeNode = node->suffix_link;
                } else {
                    activeNode = root;
                    activeLen = remaining - 1;
                }
            } else {
                activeLen = end - start + 1;
            }
        } else { // stop at the middle of an edge
            char c = text[end], edge_c = text[node->links[text[start]]->start + end - start];
            if (edge_c != c) {
                Node *original_node = node->links[text[start]];
                Node *split_node = make_node(node, original_node->start,
                                             original_node->start + end - start - 1, false);
                node->links[text[start]] = split_node;
                split_node->links[c] = make_node(split_node, end, end, true);
                split_node->links[edge_c] = original_node;
                split_node->depth = node->depth + split_node->get_length(i);
                original_node->parent = split_node;
                original_node->start = original_node->start + end - start;
                if (lastNode != root) {
                    lastNode->suffix_link = split_node;
                }
                lastNode = split_node;
                remaining--;
                endPhase = false;
                if (activeNode == root && activeLen > 0) {
                    activeLen--;
                }
                if (node->suffix_link) {
                    activeNode = node->suffix_link;
                } else {
                    activeNode = root;
                    activeLen = remaining - 1;
                }
            } else if (1 + end - start == node->links[text[start]]->get_length(i) &&
                       node->links[text[start]]->is_leaf) {
                remaining--;
                endPhase = false;
                if (activeNode == root && activeLen > 0) {
                    activeLen--;
                }
                if (node->suffix_link) {
                    activeNode = node->suffix_link;
                } else {
                    activeNode = root;
                    activeLen = remaining - 1;
                }
            } else {
                activeLen = end - start + 1;
            }
        }
    };

    for (; i < n; i++) {
        sEnd = i;
        while (sNode->links.count(text[sStart]) > 0 &&
               sEnd - sStart >= sNode->links[text[sStart]]->get_length(i)) {
            sNode = sNode->links[text[sStart]];
            sStart += sNode->get_length(i);
        }
        if (sNode->links.count(text[sStart]) == 0 ||
            text[sNode->links[text[sStart]]->start + sEnd - sStart] !=
                text[i]) { // suffix not found
            if (sNode != root || sStart < sEnd) {
                s_vector.push_back(i - 1);
                if (sNode->links.count(text[sStart]) == 0) {
                    i_vector.push_back(sNode->start - sNode->parent->depth);
                } else {
                    i_vector.push_back(sNode->links[text[sStart]]->start - sNode->depth);
                }
                sStart = i;
            }
            sNode = root;
            if (sNode->links.count(text[sStart]) == 0) { // new Char
                s_vector.push_back(i);
                i_vector.push_back(-1);
                sStart = i + 1;
            }
        }
        remaining++;
        endPhase = false;
        lastNode = root;
        while (remaining > 0 && !endPhase) {
            addString(activeNode, i - activeLen, i);
        }
    }

    if (n > 1 && sStart != i) { // for no '$' appended to the string
        s_vector.push_back(n - 1);
        i_vector.push_back(sNode->links[text[sStart]]->start - sNode->depth);
    }
}

void SA_parsing(const std::string &text, std::vector<int> &s_vector, std::vector<int> &i_vector,
                SAParsingPhaseProfile *profile) {
    std::vector<int> sa, lcp;
    int n = text.size(); // text = {input text} * 2 + '$'
    sa_lcp_construction(text, sa, lcp, profile == nullptr ? nullptr : &profile->suffix);

    const auto postprocess_begin = profile == nullptr ? std::chrono::steady_clock::time_point{}
                                                      : std::chrono::steady_clock::now();
    int i = 1;
    std::vector<int> pos(n, 0), len(n, 0);
    std::stack<int> stk;
    stk.push(0);
    while (i < n) {
        while (i < n && lcp[i] >= lcp[stk.top()]) {
            stk.push(i++);
        }
        int i1 = stk.top(), p1 = sa[i1], l1 = lcp[i1];
        stk.pop();
        do {
            int i2 = stk.top(), p2 = sa[i2], l2 = lcp[i2];
            stk.pop();
            if (p1 > p2) {
                std::swap(p1, p2);
                std::swap(i1, i2);
            }

            pos[p2] = p1;
            len[p2] = l1;

            l1 = l2;
        } while (!stk.empty() && i < n && lcp[stk.top()] > lcp[i]);
        sa[i1] = p1;
        lcp[i1] = l1;
        stk.push(i1);
    }
    int p1 = sa[stk.top()], l1 = lcp[stk.top()];
    stk.pop();
    while (!stk.empty()) {
        int p2 = sa[stk.top()], l2 = lcp[stk.top()];
        stk.pop();
        if (p1 < p2) {
            pos[p2] = p1;
            len[p2] = l1;
        } else {
            pos[p1] = p2;
            len[p1] = l1;
            p1 = p2;
        }
        l1 = l2;
    }
    pos[p1] = p1;
    len[p1] = l1;

    s_vector.assign({-1});
    i_vector.assign({-1});
    i = 0;
    while (i < n) {
        if (len[i] == 0) { // new char
            i_vector.push_back(-1);
            s_vector.push_back(i);
            i++;
        } else {
            i_vector.push_back(pos[i]);
            s_vector.push_back(i + len[i] - 1);
            i += len[i];
        }
    }
    if (profile != nullptr) {
        profile->factor_postprocess_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
                                              std::chrono::steady_clock::now() - postprocess_begin)
                                              .count();
    }
}

void SA_parsing_no_lcp(const std::string &text, std::vector<int> &s_vector,
                       std::vector<int> &i_vector, SAParsingPhaseProfile *profile) {
    const int n = static_cast<int>(text.size());
    std::vector<int> sa;

    const auto suffix_begin = profile == nullptr ? std::chrono::steady_clock::time_point{}
                                                 : std::chrono::steady_clock::now();
    sa_construction(text, sa);
    if (profile != nullptr) {
        profile->suffix.sa_build_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
                                           std::chrono::steady_clock::now() - suffix_begin)
                                           .count();
    }

    const auto parsing_begin = profile == nullptr ? std::chrono::steady_clock::time_point{}
                                                  : std::chrono::steady_clock::now();
    const auto candidate_begin = parsing_begin;

    // While positions are removed from right to left, the surviving suffixes
    // are exactly those that begin before the current position.  Its two
    // lexicographic neighbours are sufficient candidates for the longest
    // previous factor.
    std::vector<int> inverse_sa(n);
    std::vector<int> previous_rank(n);
    std::vector<int> next_rank(n);
    std::vector<int> psv(n, -1);
    std::vector<int> nsv(n, -1);
    for (int rank = 0; rank < n; ++rank) {
        inverse_sa[sa[rank]] = rank;
        previous_rank[rank] = rank - 1;
        next_rank[rank] = rank + 1;
    }

    for (int position = n - 1; position >= 0; --position) {
        const int rank = inverse_sa[position];
        const int previous = previous_rank[rank];
        const int next = next_rank[rank];
        if (previous >= 0)
            psv[position] = sa[previous];
        if (next < n)
            nsv[position] = sa[next];
        if (previous >= 0)
            next_rank[previous] = next;
        if (next < n)
            previous_rank[next] = previous;
    }

    if (profile != nullptr) {
        profile->candidate_build_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
                                           std::chrono::steady_clock::now() - candidate_begin)
                                           .count();
    }

    const auto phrase_begin = profile == nullptr ? std::chrono::steady_clock::time_point{}
                                                 : std::chrono::steady_clock::now();

    s_vector.assign(1, -1);
    i_vector.assign(1, -1);
    int position = 0;
    while (position < n) {
        auto match_length = [&](int source) {
            int length = 0;
            if (source < 0)
                return length;
            while (position + length < n && source + length < n &&
                   text[position + length] == text[source + length]) {
                ++length;
            }
            return length;
        };

        const int psv_length = match_length(psv[position]);
        const int nsv_length = match_length(nsv[position]);
        int factor_length;
        int source;
        if (psv_length >= nsv_length) {
            factor_length = psv_length;
            source = psv[position];
        } else {
            factor_length = nsv_length;
            source = nsv[position];
        }

        if (factor_length == 0) {
            factor_length = 1;
            source = -1;
        }
        s_vector.push_back(position + factor_length - 1);
        i_vector.push_back(source);
        position += factor_length;
    }

    if (profile != nullptr) {
        profile->phrase_compare_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
                                          std::chrono::steady_clock::now() - phrase_begin)
                                          .count();
        profile->factor_postprocess_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
                                              std::chrono::steady_clock::now() - parsing_begin)
                                              .count();
    }
}

void SA_parsing_no_lcp_stack(const std::string &text, std::vector<int> &s_vector,
                             std::vector<int> &i_vector, SAParsingPhaseProfile *profile) {
    const int n = static_cast<int>(text.size());
    std::vector<int> sa;

    const auto suffix_begin = profile == nullptr ? std::chrono::steady_clock::time_point{}
                                                 : std::chrono::steady_clock::now();
    sa_construction(text, sa);
    if (profile != nullptr) {
        profile->suffix.sa_build_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
                                           std::chrono::steady_clock::now() - suffix_begin)
                                           .count();
    }

    const auto parsing_begin = profile == nullptr ? std::chrono::steady_clock::time_point{}
                                                  : std::chrono::steady_clock::now();
    const auto candidate_begin = parsing_begin;

    std::vector<int> psv(n, -1);
    std::vector<int> nsv(n, -1);

    // KKP3: the already-scanned part of SA is reused as an increasing stack
    // of text positions.  Before scan reaches index i, top < i, so SA[i] has
    // not been overwritten and can still be read safely.  The -1 value at the
    // end is a virtual sentinel that flushes the stack.
    int top = -1;
    for (int scan = 0; scan <= n; ++scan) {
        const int value = scan < n ? sa[scan] : -1;
        while (top >= 0 && sa[top] > value) {
            const int suffix = sa[top--];
            nsv[suffix] = value;
            psv[suffix] = top >= 0 ? sa[top] : -1;
        }
        if (scan < n) {
            sa[++top] = value;
        }
    }

    if (profile != nullptr) {
        profile->candidate_build_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
                                           std::chrono::steady_clock::now() - candidate_begin)
                                           .count();
    }

    const auto phrase_begin = profile == nullptr ? std::chrono::steady_clock::time_point{}
                                                 : std::chrono::steady_clock::now();
    s_vector.assign(1, -1);
    i_vector.assign(1, -1);
    int position = 0;
    while (position < n) {
        auto match_length = [&](int source) {
            int length = 0;
            if (source < 0)
                return length;
            while (position + length < n && source + length < n &&
                   text[position + length] == text[source + length]) {
                ++length;
            }
            return length;
        };

        const int psv_length = match_length(psv[position]);
        const int nsv_length = match_length(nsv[position]);
        int factor_length;
        int source;
        if (psv_length >= nsv_length) {
            factor_length = psv_length;
            source = psv[position];
        } else {
            factor_length = nsv_length;
            source = nsv[position];
        }

        if (factor_length == 0) {
            factor_length = 1;
            source = -1;
        }
        s_vector.push_back(position + factor_length - 1);
        i_vector.push_back(source);
        position += factor_length;
    }

    if (profile != nullptr) {
        profile->phrase_compare_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
                                          std::chrono::steady_clock::now() - phrase_begin)
                                          .count();
        profile->factor_postprocess_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
                                              std::chrono::steady_clock::now() - parsing_begin)
                                              .count();
    }
}
