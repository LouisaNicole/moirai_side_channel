<p align="center">
  <h3 align="center">From Memorization to Generalization: A Practical Neural Network Prefetching Framework
  </h3>
</p>

<p align="center">
    <a href="LICENSE">
        <img alt="GitHub" src="https://img.shields.io/badge/License-MIT-yellow.svg">
    </a>
  <a href="https://doi.org/10.5281/zenodo.19447159">
    <img alt="Zenodo" src="https://img.shields.io/badge/Zenodo-Traces-blue.svg">
  </a>
  <a href="https://doi.org/10.5281/zenodo.19450687">
    <img alt="Zenodo Source Code" src="https://img.shields.io/badge/Zenodo-Source%20Code-0E76A8.svg">
  </a>
</p>

## Overview

Moirai is a lightweight and accurate L1D prefetcher based on a Binarized Temporal Convolutional Network (CaPNet). It is designed to accurately predict complex memory access patterns while maintaining a low hardware overhead.

This repository contains the artifact for the paper: **"From Memorization to Generalization: A Practical Neural Network Prefetching Framework"**.

The framework is built upon the [ChampSim simulator](https://github.com/ChampSim/ChampSim) and the [Hermes](https://github.com/CMU-SAFARI/Hermes) infrastructure.

## Prerequisites

The infrastructure has been tested with the following system configuration:

  * cmake 3.20.2
  * gcc v6.3.0
  * perl v5.24.1
  * python3
  * xz v5.2.5
  * gzip v1.6

## Installation

1. Set the environment variable:
   ```bash
   source setvars.sh
   ```
2. Download and build the `libbf` bloom filter library:
   ```bash
   git clone https://github.com/mavam/libbf.git libbf
   cd libbf/
   mkdir build && cd build/
   cmake ../
   make clean && make -j
   ```
   Note: If compilation fails, fix it by adding #include <cstdint> to libbf/src/bitvector.cpp
   ``` bash 
   sed -i '1i #include <cstdint>' src/bitvector.cpp 
   ```
3. Build the ChampSim binary for Moirai:
   
   **Configuration A: No prefetcher latency for Baseline and SOTA**
   ```bash
   cd $MOIRAI_HOME
   ./build_champsim.sh isca_config multi multi multi multi 1 1 0
   mv bin/isca_config-tagescl-no-multi-multi-multi-multi-1core-1ch bin/isca_config-no_lat-1core-1ch
   ```
   
   **Configuration B: 3-cycle prefetcher latency for Moirai**

   Modify `inc/uarch/isca_config.h` to set `#define L1D_PREFETCHER_LATENCY 3` (default is 0), then build:
   ```bash
   ./build_champsim.sh isca_config multi multi multi multi 1 1 0
   mv bin/isca_config-tagescl-no-multi-multi-multi-multi-1core-1ch bin/isca_config-3_lat-1core-1ch
   ```

## Preparing Traces
Download the evaluated trace archive parts from Zenodo, and place all files in the same directory.

Expected files and checksums:

- `trace_part_aa` (md5: `b8245ad515f5303353c896cc0222181f`)
- `trace_part_ab` (md5: `379221736ddabc2441c1883b8c9145e0`)
- `trace_part_ac` (md5: `7cc400bcfc98e0f9c4103bf11d1dc20c`)
- `trace_part_ad` (md5: `45ddb23189db7d172379ed378c0b9ea1`)
- `trace_part_ae` (md5: `08793fcac331f8f05cdfb4bfd4533ccd`)

Optional: verify file integrity before extraction.

```bash
md5sum trace_part_*
```

Merge and extract the traces before running experiments:

```bash
cat trace_part_aa trace_part_ab trace_part_ac trace_part_ad trace_part_ae > traces.zip
mkdir -p traces
unzip traces.zip -d traces
```

## Experimental Workflow

### 1. Create experiments
Use the `create_jobfile.py` script to generate a jobfile:

first, change the `ISCA26_AE.exp` file to choose the target baseline and keep the code commented out Moirai like this: 
```
nopref              $(BASE)
ppf                 $(BASE) $(PPF)
berti               $(Berti)
ipcp                      $(IPCP)
pythia_with_hermes_o    $(BASE) $(PYTHIA) $(OCP_PERC) $(HERMES_O)

#moirai        $(Moirai)
```
```bash
python3 $MOIRAI_HOME/scripts/create_jobfile.py \
    --exe $MOIRAI_HOME/bin/isca_config-no_lat-1core-1ch \
    --tlist ISCA26_AE.tlist \
    --exp ISCA26_AE.exp \
    --local 1 \
    --num_parallel 8 > jobfile_baseline.sh
```
Then, change the `ISCA26_AE.exp` file to choose the Moirai and keep the code commented out baseline like this: 
```
#nopref              $(BASE)
#ppf                 $(BASE) $(PPF)
#berti               $(Berti)
#ipcp                      $(IPCP)
#pythia_with_hermes_o    $(BASE) $(PYTHIA) $(OCP_PERC) $(HERMES_O)

moirai        $(Moirai)
```
```bash
python3 $MOIRAI_HOME/scripts/create_jobfile.py \
    --exe $MOIRAI_HOME/bin/isca_config-no_lat-1core-1ch \
    --tlist ISCA26_AE.tlist \
    --exp ISCA26_AE.exp \
    --local 1 \
    --num_parallel 8 > jobfile_moirai.sh
```

### 2. Run the jobs
```bash
mkdir output
cd output 
nohup bash ../jobfile_baseline.sh &
nohup bash ../jobfile_moirai.sh &
```

## Code Structure
- `prefetcher/moirai.cc` & `inc/moirai.h`: Implementation of the Moirai prefetcher and CaPNet model.
- `inc/uarch/isca_config.h`: Processor configuration used for ISCA 2026 evaluation.
- `ISCA26_AE.exp`: Experiment configuration file.
- `ISCA26_AE.tlist`: Trace list for evaluation.

## License
This project is licensed under the MIT License. See the `LICENSE` file for details.
ChampSim is licensed under the Apache License 2.0. See `LICENSE.ChampSim` for details.
