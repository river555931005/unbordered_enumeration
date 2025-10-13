# Unbordered Words Enumeration

This project provides an implementation for **enumerating unbordered words** of length up to \( n \),  
where each character is drawn from an alphabet of size \( \sigma \).

Each unbordered word is represented in an **implicit form**, storing its **Lyndon conjugate** and the corresponding **border correlation function**.  
The implementation supports multiple algorithms and evaluation modes for analyzing efficiency and compression ratio.

---

## Dependencies

This project depends on the following external libraries:

- **[libdivsufsort](https://github.com/y-256/libdivsufsort)**  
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
The program will randomly generate [repeat] strings of length [length] and evaluate the time consumption (ms) for building the border correlation function by using the KMP and Algorithm~1.
```bash
./exp 1 [alphabet_size, length, repeat, len_gap]
```

3. Compute the border correlation function of a string
```bash
./exp 2 [string]
```

4. (Sampled) enumeration evaluation between the implicit one and the Nielsen's algorithm
```bash
./exp 3 [alphabet_size, len, sample_number]
```
