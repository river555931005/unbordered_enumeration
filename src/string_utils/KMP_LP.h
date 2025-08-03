#include <string>
#include <vector>
#include <iostream>

// An O (n log n) algorithm for finding all repetitions in a string
// doi: 10.1016/0196-6774(84)90021-X
// section_2 (algorithm_1)
void KMP_LP(std::vector<int> &LP, const std::string &word) {
    int n = word.size(), j = 0;
    LP.resize(n);
    LP[0] = -1;
    
    while (j + 1 < n && word[j] == word[j+1]) { j++; }
    LP[1] = j;

    int k = 1, len = 0;

    for (int i = 2; i < n; i++) {
        len = k + LP[k] - i; // [i, k+LP[k]-1]
        if (LP[i-k] < len) {
            LP[i] = LP[i-k];
        } else {
            if (i >= k + LP[k] - 1) { j = 0; }
            else { j = len - 1; }

            while (j + i < n && word[j] == word[j+i]) { j++; }
            LP[i] = j;
            k = i;
        }
    }
}

void KMP_LS(std::vector<int> &LS, const std::string &left, const std::string &right) {
    std::string concate = left + right;
    int m = left.size(), n = right.size(), j = 0;
    LS.resize(n);
    
    while (m-1-j >= 0 && left[m-1-j] == concate[m+n-1-j]) { j++; }
    LS.back() = j;

    int k = n-1, len = 0;

    for (int i = n-2; i >= 0; i--) {
        len = i - k + LS[k]; // [k-LS[k]+1, i]
        if (LS[i+n-k] < len) { // i+(n-1-k)
            LS[i] = LS[i+n-k];
        } else {
            if (i <= k - LS[k] + 1) { j = 0; }
            else { j = len - 1; }

            while (m-1-j >= 0 && left[m-1-j] == concate[m+i-j]) { j++; }
            LS[i] = j;
            k = i;
        }
    }
}