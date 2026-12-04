---
title: Home
---
# Monero C

A C ABI for creating Monero applications using RPC and FFI bindings, on top of [monero-cpp](https://github.com/woodser/monero-cpp).

!!! warning

    monero-c is currently under maintenance and unfunded, expect bugs and breaking changes.

--8<-- "README.md:features"

| Section | What it has |
| --- | --- |
| [Getting Started](getting_started/installation.md) | the packages, and how to build from source |
| [Guides](guides/wallets.md) | what to know about wallets, results, memory and threads |
| [API Reference](api/index.md) | the functions that take or return JSON, each with indented examples |
| [Data Model](data-model/index.md) | every field of every JSON |
| [C API (Doxygen)](https://libmonero.github.io/monero-c/doxygen/) | all the functions, types and headers |

## Architecture

![The layers of monero-c: applications, the C ABI, monero-cpp and monero-project](images/architecture.png)

## Sample code

--8<-- "README.md:sample"
