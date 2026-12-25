## What and why

<!-- What does this change, and what problem does it solve? Link the issue if there is one. -->

## How it was tested

<!-- QEMU boards, real hardware (Pi 4), new or changed zztest cases. Paste relevant output. -->

## Checklist

- [ ] Builds with no warnings on every preset CI runs (ARMv7-A and AArch64)
- [ ] `smoke` passes
- [ ] `doc-check` is clean: every new function, type and macro has a Doxygen `@brief`
- [ ] Code outside `arch/` is correct at both 32 and 64 bits (`uintptr_t` for addresses)
- [ ] Architecture-specific code stays under `arch/`
- [ ] Commit titles follow Conventional Commits with a scope, e.g. `fix(irq): ...`
- [ ] Any ABI change (`abi/`) is called out below, with the matching zuzuOS change linked
- [ ] I reviewed and understand every line, including any LLM-assisted code (see CONTRIBUTING.md)

## ABI or behaviour changes

<!-- Syscall, object or layout changes userspace will notice. "None" if none. -->
