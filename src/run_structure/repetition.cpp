#include "repetition.h"

// for the concatenation of two strings tu, offset = |t|
void find_right_repetition(const int offset, const std::string &left, const std::string &right, std::vector<std::tuple<int, int, int>> &results) {
    int n = right.size();
    std::string concate = left+right;
    std::vector<int> LP(n, 0), LS(n, 0);
    KMP_LP_pattern(LP, right);
    KMP_LS_text(LS, left, concate);

    for (int i = 0; i+1 < n; i++) {
        if (LS[i]+LP[i+1] >= i+1 && LS[i] > 0) { // LS[i] > 0 to ensure one character occurs in t
            results.push_back({offset-LS[i], offset+i+LP[i+1], i+1}); // {begin, end, period}
        }
    }
    if (LS[n-1] >= n) {
        results.push_back({offset-LS[n-1], offset+n-1, n}); // {begin, end, period}
    }
}

void find_left_repetition(const int offset, const std::string &left, const std::string &right, std::vector<std::tuple<int, int, int>> &results) {
    int n = left.size();
    std::string concate = left+right;
    std::vector<int> LP(n, 0), LS(n, 0);
    KMP_LP_text(LP, right, concate);
    KMP_LS_pattern(LS, left);

    if (LP[0] >= n) {
        results.push_back({offset-n, offset+LP[0]-1, n}); // {begin, end, period}
    }
    for (int i = 1; i < n; i++) {
        if (LS[i-1]+LP[i] >= n-i && LP[i] > 0) { // LP[i] > 0 to ensure one character occurs in u
            results.push_back({offset-LS[i-1]-n+i, offset+LP[i]-1, n-i}); // {begin, end, period}
        }
    }
}

// text.back() is the unique symbol, '$'
// void find_all_repetition(const std::string text, std::vector<std::tuple<int, int, int>> &results) {
//     int n = text.size();
//     std::vector<int> s_vector, i_vector;
//     ST_parsing(text, s_vector, i_vector);

//     int m = s_vector.size();
//     for (int i = 2; i < m; i++) {
//         std::string left, right;

//         int left_len = 2*(s_vector[i-1]-s_vector[i-2]) + (s_vector[i]-s_vector[i-1]),
//             left_begin = s_vector[i-1] - left_len + 1;
//         if (left_begin < 0) {
//             left = text.substr(0, s_vector[i-1]);
//         } else {
//             left = text.substr(left_begin, left_len);
//         }

//         right = text.substr(s_vector[i-1]+1, s_vector[i]-s_vector[i-1]);


//     }
// }