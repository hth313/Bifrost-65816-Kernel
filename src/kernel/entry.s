              .public _jumptable_start

#define SYSCALL_ENTRY(slot, ret, name, args, params) .extern name
#include <bifrost_syscalls.def>
#undef SYSCALL_ENTRY

        .section jumptable, text, root
_jumptable_start:
#define SYSCALL_ENTRY(slot, ret, name, args, params) jmp long:name
#include <bifrost_syscalls.def>
#undef SYSCALL_ENTRY
