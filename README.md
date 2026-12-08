# zuzu

![Boot screen](docs/img/shell_new.png)

zuzu is a education/learning microkernel written from scratch in C and ARM assembly targeting IoT devices. **zuzuOS** is the userspace that runs on top of it with drivers, services for protocol stacks, shell and otehr applications. Microkernels have a reputation for being too slow for practical use, mostly due to Mach. zuzu is an argument that this is no longer true for the embedded, IoT, and router-class systems.

This repository is the kernel and its SDK (`abi/`, `common/`). zuzuOS lives in
[kagantmr/zuzuos](https://github.com/kagantmr/zuzuos), which carries zuzu as a submodule.

## Build

Needs CMake 3.31+, Ninja, Python 3 (`pip install -r requirements.txt`), and an
`arm-none-eabi-` or `aarch64-none-elf-` GCC. There is one preset per board:

```bash
cmake --list-presets
```

```bash
cmake --preset arm-vexpress-a15
```

```bash
cmake --build --preset arm-vexpress-a15
```

```bash
cmake --build --preset arm-vexpress-a15 --target smoke
```

`smoke` boots the kernel under QEMU with `tests/init`, a minimal root service.
Other targets: `run`, `debug`, `menuconfig`, `hal-check`, `sep-check`,
`doc-check`, `analyze`, `bootfs` (Pi 4). `cmake --install build/<preset> --prefix <dir>`
installs the kernel SDK that zuzuOS builds against.

## About

This began as a hobby project, a way to put every piece of systems programming I cared about into one place and became a master's thesis and undergraduate capstone. It is still the project I most wanted to build in my life. It is named after our family cat, Zuzu, a Scottish Fold.

## Design

The zuzu kernel revolves entirely around managing the **five types of objects** that userspace uses: Spaces, Tasks, Regions (currently Memory), Ports and Events. zuzu argues that these five objects, when designed the right way, are sufficient to describe what an IoT system will need.

## Status

zuzu is still under active development. Contributions are appreciated, please read CONTRIBUTING.md!

### zuzu

| Feature                                                | Status  | Version (planned or complete) |
| ------------------------------------------------------ | ------- | ----------------------------- |
| Groundwork: Boot code, UART, DTB parsing, ARM code     | done    | Loaf                          |
| Memory management (PMM, VMM, demand paging groundwork) | done    | Loaf                          |
| Task lifecycle & scheduling                            | done    | Loaf                          |
| Loaf rewrite                                           | done    | Prowl                         |
| Object management                                      | done    | Prowl                         |
| AArch64 port                                           | done    | Prowl 2.1.1                   |
| Settlement of the object model semantics               | pending | Knead                         |
| Global lap and SMP                                     | done    | Knead                         |

### zuzuOS

| Feature                             | Status  | Version (planned or complete) |
| ----------------------------------- | ------- | ----------------------------- |
| User: Booting into a shell          | done    | zuzuOS v0.5                   |
| BSP: UART & SD card drivers         | done    | zuzuOS v0.5                   |
| Network stack: link layer, IP       | done    | zuzuOS v0.7                   |
| Network stack: UDP & TCP            | done    | zuzuOS v0.8                   |
| BSP: Graphics stack & KMI drivers   | done    | zuzuOS v0.8                   |
| Raspberry Pi 4: Ethernet (GENET)    | done    | zuzuOS v0.8                   |
| Network stack: multiple devices     | pending | zuzuOS v0.8                   |
| Resurrection: Driver crash recovery | pending | zuzuOS v0.8                   |
| Resurrection: Full crash recovery   | pending | zuzuOS v0.9                   |
| User: full user acct support        | pending | zuzuOS v1.0 Sherbet           |

## Documentation

All documentation is at the zuzu docs website. 
Visit [zuzukernel.com](https://zuzukernel.com) for the latest information on the kernel, userspace, and development.


## Third-party components

zuzu's own code is MIT-licensed. The components below keep their own licenses.

| Component         | Location                   | License       | Upstream                                                        |
| ----------------- | -------------------------- | ------------- | --------------------------------------------------------------- |
| libfdt            | `vendor/libfdt/`           | BSD-2-Clause  | [dgibson/dtc](https://github.com/dgibson/dtc)                   |
| Kconfiglib 14.1.0 | `vendor/kconfiglib/`       | ISC           | [ulfalizer/Kconfiglib](https://github.com/ulfalizer/Kconfiglib) |

## Credits

- zuzu logo designed by Zoz
- zuzuFONT designed by Esther (fbcons)
