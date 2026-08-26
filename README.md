# Unbordered Words Enumeration

This project provides an implementation for **enumerating unbordered words** of length up to \( n \),  
where each character is drawn from an alphabet of size \( \sigma \).

Each unbordered word is represented in an **implicit form**, storing its **Lyndon conjugate** and the corresponding **border correlation function**.  
The implementation supports multiple algorithms and evaluation modes for analyzing efficiency and compression ratio.

---

## Dependencies

This project depends on the following external libraries:

- **[libsais](https://github.com/IlyaGrebnov/libsais)**
  Used for **suffix array** and **LCP construction** in border correlation computations.

- **[GoogleTest](https://github.com/google/googletest)**  
  Used for **unit testing** under the `tests/` directory.

### Installation (Ubuntu example)
```bash
sudo apt install libdivsufsort-dev
sudo apt install libgtest-dev
```

## Compilation

We use **CMake** to build the project:

```bash
mkdir build
cd build
cmake ..
make
```

## Run

Follow the steps below to perform different evaluations and experiments related to
unbordered word enumeration and border correlation function construction.

1. Enumeration evaluation between the implicit one and the Nielsen's algorithm
The log is stored in the file "size_log".
```bash
./exp 0 [alphabet_size, max_length]
```

2. Border correlation function building evaluation
The program randomly generates [repeat] strings of length [length] and reports the average time in microseconds for KMP, specialized LZ factorization, specialized Main-Lorentz, the Lyndon backend, and the NSS runs backend. All four backends must agree on the indicator or the run aborts.
```bash
./exp 1 [alphabet_size, length, repeat]
```

3. Compute the border correlation function of a string
```bash
./exp 2 [string]
```

4. (Sampled) enumeration evaluation between the implicit one and the Nielsen's algorithm
```bash
./exp 3 [alphabet_size, len, sample_number]
```

5. Compare the four repetition backends on a specified word without printing its conjugates
```bash
./exp 4 [word, repeat]
```
