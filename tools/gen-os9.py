#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Generate include/os9calls.h: inline C functions for the OS-9 system calls.

Each call is a "trap #0" with the function code in the next word. The
registers hold the arguments and the results, as the OS-9 Technical Manual
(version 2.4) gives them for each call. On an error the carry flag is set
and d1.w is the error code.

Each generated function is named os9_<call> (F$Link is os9_link), takes the
inputs in register order and then a pointer for each output (a NULL
pointer skips the output), and returns 0 or the OS-9 error code.

    gen-os9.py > include/os9calls.h
"""

import sys

# (name, code, summary, inputs, outputs). An input or output is
# (register, C type, parameter name). The C type of an output is the type
# that its pointer points to.
CALLS = [
    # User-state system calls.
    ('F$Link', 0x00, 'Link to a memory module by name',
     [('d0', 'unsigned short', 'type_lang'), ('a0', 'const char *', 'name')],
     [('d0', 'unsigned short', 'type_lang'), ('d1', 'unsigned short', 'attr_rev'),
      ('a0', 'const char *', 'name_end'), ('a1', 'void *', 'entry'),
      ('a2', 'void *', 'module')]),
    ('F$Load', 0x01, 'Load modules from a file and link the first one',
     [('d0', 'unsigned char', 'mode'), ('d1', 'unsigned long', 'color'),
      ('a0', 'const char *', 'path')],
     [('d0', 'unsigned short', 'type_lang'), ('d1', 'unsigned short', 'attr_rev'),
      ('a0', 'const char *', 'path_end'), ('a1', 'void *', 'entry'),
      ('a2', 'void *', 'module')]),
    ('F$UnLink', 0x02, 'Unlink a module by its address',
     [('a2', 'void *', 'module')], []),
    ('F$Fork', 0x03, 'Create a process that runs a module',
     [('d0', 'unsigned short', 'type_rev'), ('d1', 'unsigned long', 'extra_mem'),
      ('d2', 'unsigned long', 'param_size'), ('d3', 'unsigned short', 'paths'),
      ('d4', 'unsigned short', 'priority'), ('a0', 'const char *', 'name'),
      ('a1', 'const void *', 'params')],
     [('d0', 'unsigned short', 'pid'), ('a0', 'const char *', 'name_end')]),
    ('F$Wait', 0x04, 'Wait for a child process to end',
     [], [('d0', 'unsigned short', 'pid'), ('d1', 'unsigned short', 'status')]),
    ('F$Chain', 0x05, 'Replace the process with a new module (returns only on an error)',
     [('d0', 'unsigned short', 'type_lang'), ('d1', 'unsigned long', 'extra_mem'),
      ('d2', 'unsigned long', 'param_size'), ('d3', 'unsigned short', 'paths'),
      ('d4', 'unsigned short', 'priority'), ('a0', 'const char *', 'name'),
      ('a1', 'const void *', 'params')], []),
    ('F$Exit', 0x06, 'End the process (does not return)',
     [('d1', 'unsigned short', 'status')], []),
    ('F$Mem', 0x07, 'Resize the data area of the process',
     [('d0', 'unsigned long', 'size')],
     [('d0', 'unsigned long', 'size'), ('a1', 'void *', 'end')]),
    ('F$Send', 0x08, 'Send a signal to a process (0: all processes)',
     [('d0', 'unsigned short', 'pid'), ('d1', 'unsigned short', 'signal')], []),
    ('F$Sleep', 0x0A, 'Sleep for ticks (high bit set: 256ths of a second)',
     [('d0', 'unsigned long', 'ticks')], [('d0', 'unsigned long', 'remaining')]),
    ('F$SSpd', 0x0B, 'Suspend a process',
     [('d0', 'unsigned short', 'pid')], []),
    ('F$ID', 0x0C, 'Get the process ID, the group/user ID and the priority',
     [], [('d0', 'unsigned short', 'pid'), ('d1', 'unsigned long', 'group_user'),
          ('d2', 'unsigned short', 'priority')]),
    ('F$SPrior', 0x0D, 'Set the priority of a process',
     [('d0', 'unsigned short', 'pid'), ('d1', 'unsigned short', 'priority')], []),
    ('F$STrap', 0x0E, 'Set the error trap handlers',
     [('a0', 'void *', 'stack'), ('a1', 'const void *', 'table')], []),
    ('F$PErr', 0x0F, 'Print an error message',
     [('d0', 'unsigned short', 'path'), ('d1', 'unsigned short', 'error')], []),
    ('F$PrsNam', 0x10, 'Parse a path name element',
     [('a0', 'const char *', 'name')],
     [('d0', 'unsigned char', 'delimiter'), ('d1', 'unsigned short', 'length'),
      ('a0', 'const char *', 'element'), ('a1', 'const char *', 'last')]),
    ('F$CmpNam', 0x11, 'Compare a name with a pattern (0: they match)',
     [('d1', 'unsigned short', 'length'), ('a0', 'const char *', 'pattern'),
      ('a1', 'const char *', 'target')], []),
    ('F$SchBit', 0x12, 'Search a bit map for free bits',
     [('d0', 'unsigned short', 'first'), ('d1', 'unsigned short', 'count'),
      ('a0', 'const void *', 'map'), ('a1', 'const void *', 'map_end')],
     [('d0', 'unsigned short', 'found'), ('d1', 'unsigned short', 'found_count')]),
    ('F$AllBit', 0x13, 'Set bits in a bit map',
     [('d0', 'unsigned short', 'first'), ('d1', 'unsigned short', 'count'),
      ('a0', 'void *', 'map')], []),
    ('F$DelBit', 0x14, 'Clear bits in a bit map',
     [('d0', 'unsigned short', 'first'), ('d1', 'unsigned short', 'count'),
      ('a0', 'void *', 'map')], []),
    ('F$Time', 0x15, 'Get the date and time (format 0 to 3)',
     [('d0', 'unsigned short', 'format')],
     [('d0', 'unsigned long', 'time'), ('d1', 'unsigned long', 'date'),
      ('d2', 'unsigned short', 'weekday'), ('d3', 'unsigned long', 'ticks')]),
    ('F$STime', 0x16, 'Set the date and time',
     [('d0', 'unsigned long', 'time'), ('d1', 'unsigned long', 'date')], []),
    ('F$CRC', 0x17, 'Update a module CRC accumulator with data',
     [('d0', 'unsigned long', 'count'), ('d1', 'unsigned long', 'crc'),
      ('a0', 'const void *', 'data')],
     [('d1', 'unsigned long', 'crc')]),
    ('F$GPrDsc', 0x18, 'Copy a process descriptor',
     [('d0', 'unsigned short', 'pid'), ('d1', 'unsigned short', 'size'),
      ('a0', 'void *', 'buffer')], []),
    ('F$GBlkMp', 0x19, 'Get the free memory map',
     [('d0', 'unsigned long', 'start'), ('d1', 'unsigned long', 'size'),
      ('a0', 'void *', 'buffer')],
     [('d0', 'unsigned long', 'block_size'), ('d1', 'unsigned long', 'fragments'),
      ('d2', 'unsigned long', 'total'), ('d3', 'unsigned long', 'free')]),
    ('F$GModDr', 0x1A, 'Copy the module directory',
     [('d1', 'unsigned long', 'size'), ('a0', 'void *', 'buffer')],
     [('d1', 'unsigned long', 'copied')]),
    ('F$CpyMem', 0x1B, 'Copy memory of another process',
     [('d0', 'unsigned short', 'pid'), ('d1', 'unsigned long', 'count'),
      ('a0', 'const void *', 'from'), ('a1', 'void *', 'to')], []),
    ('F$SUser', 0x1C, 'Set the group/user ID',
     [('d1', 'unsigned long', 'group_user')], []),
    ('F$UnLoad', 0x1D, 'Unlink a module by name and type',
     [('d0', 'unsigned short', 'type_lang'), ('a0', 'const char *', 'name')],
     [('a0', 'const char *', 'name_end')]),
    ('F$GPrDBT', 0x1F, 'Copy the process descriptor block table',
     [('d1', 'unsigned long', 'size'), ('a0', 'void *', 'buffer')],
     [('d1', 'unsigned long', 'copied')]),
    ('F$Julian', 0x20, 'Convert a Gregorian date and time to Julian',
     [('d0', 'unsigned long', 'time'), ('d1', 'unsigned long', 'date')],
     [('d0', 'unsigned long', 'seconds'), ('d1', 'unsigned long', 'julian')]),
    ('F$TLink', 0x21, 'Install a user trap handler module',
     [('d0', 'unsigned short', 'trap'), ('d1', 'unsigned long', 'extra_mem'),
      ('a0', 'const char *', 'name')],
     [('a0', 'const char *', 'name_end'), ('a1', 'void *', 'entry'),
      ('a2', 'void *', 'module')]),
    ('F$DFork', 0x22, 'Fork a process for debugging',
     [('d0', 'unsigned short', 'type_rev'), ('d1', 'unsigned long', 'extra_stack'),
      ('d2', 'unsigned long', 'param_size'), ('d3', 'unsigned short', 'paths'),
      ('d4', 'unsigned short', 'priority'), ('a0', 'const char *', 'name'),
      ('a1', 'const void *', 'params'), ('a2', 'void *', 'regs')],
     [('d0', 'unsigned short', 'pid'), ('a0', 'const char *', 'name_end')]),
    ('F$DExit', 0x24, 'End a process forked with F$DFork',
     [('d0', 'unsigned short', 'pid')], []),
    ('F$DatMod', 0x25, 'Create a data module',
     [('d0', 'unsigned long', 'size'), ('d1', 'unsigned short', 'attr_rev'),
      ('d2', 'unsigned short', 'access'), ('d3', 'unsigned short', 'type_lang'),
      ('d4', 'unsigned long', 'color'), ('a0', 'const char *', 'name')],
     [('d0', 'unsigned short', 'type_lang'), ('d1', 'unsigned short', 'attr_rev'),
      ('a0', 'const char *', 'name_end'), ('a1', 'void *', 'data'),
      ('a2', 'void *', 'module')]),
    ('F$SetCRC', 0x26, 'Recompute the CRC and header parity of a module',
     [('a0', 'void *', 'module')], []),
    ('F$SetSys', 0x27, 'Read or change a system global variable',
     [('d0', 'unsigned short', 'offset'), ('d1', 'unsigned long', 'size'),
      ('d2', 'unsigned long', 'value')],
     [('d2', 'unsigned long', 'old')]),
    ('F$SRqMem', 0x28, 'Request a block of memory',
     [('d0', 'unsigned long', 'size')],
     [('d0', 'unsigned long', 'granted'), ('a2', 'void *', 'block')]),
    ('F$SRtMem', 0x29, 'Return a block of memory',
     [('d0', 'unsigned long', 'size'), ('a2', 'void *', 'block')], []),
    ('F$SysDbg', 0x52, 'Call the system debugger', [], []),
    ('F$Gregor', 0x54, 'Convert a Julian date and time to Gregorian',
     [('d0', 'unsigned long', 'seconds'), ('d1', 'unsigned long', 'julian')],
     [('d0', 'unsigned long', 'time'), ('d1', 'unsigned long', 'date')]),
    ('F$SigMask', 0x57, 'Mask or unmask signals',
     [('d0', 'unsigned long', 'reserved'), ('d1', 'unsigned long', 'level')], []),
    ('F$CCtl', 0x5A, 'Control the CPU caches',
     [('d0', 'unsigned long', 'operation')], []),
    ('F$SRqCMem', 0x5C, 'Request a block of memory of a color (type)',
     [('d0', 'unsigned long', 'size'), ('d1', 'unsigned long', 'color')],
     [('d0', 'unsigned long', 'granted'), ('a2', 'void *', 'block')]),
    ('F$Trans', 0x60, 'Translate a memory address',
     [('d0', 'unsigned long', 'size'), ('d1', 'unsigned long', 'mode'),
      ('a0', 'void *', 'block')],
     [('d0', 'unsigned long', 'translated_size'), ('a0', 'void *', 'translated')]),
    # I/O system calls.
    ('I$Attach', 0x80, 'Attach a device',
     [('d0', 'unsigned char', 'mode'), ('a0', 'const char *', 'name')],
     [('a2', 'void *', 'device')]),
    ('I$Detach', 0x81, 'Detach a device',
     [('a2', 'void *', 'device')], []),
    ('I$Dup', 0x82, 'Duplicate a path to the lowest free path number',
     [('d0', 'unsigned short', 'path')], [('d0', 'unsigned short', 'new_path')]),
    ('I$Create', 0x83, 'Create a file',
     [('d0', 'unsigned char', 'mode'), ('d1', 'unsigned short', 'attributes'),
      ('d2', 'unsigned long', 'initial_size'), ('a0', 'const char *', 'path')],
     [('d0', 'unsigned short', 'path_number'), ('a0', 'const char *', 'path_end')]),
    ('I$Open', 0x84, 'Open a file or device',
     [('d0', 'unsigned char', 'mode'), ('a0', 'const char *', 'path')],
     [('d0', 'unsigned short', 'path_number'), ('a0', 'const char *', 'path_end')]),
    ('I$MakDir', 0x85, 'Make a directory',
     [('d0', 'unsigned char', 'mode'), ('d1', 'unsigned short', 'attributes'),
      ('d2', 'unsigned long', 'initial_size'), ('a0', 'const char *', 'path')],
     [('a0', 'const char *', 'path_end')]),
    ('I$ChgDir', 0x86, 'Change the data or execution directory',
     [('d0', 'unsigned char', 'mode'), ('a0', 'const char *', 'path')],
     [('a0', 'const char *', 'path_end')]),
    ('I$Delete', 0x87, 'Delete a file',
     [('d0', 'unsigned char', 'mode'), ('a0', 'const char *', 'path')],
     [('a0', 'const char *', 'path_end')]),
    ('I$Seek', 0x88, 'Set the file position',
     [('d0', 'unsigned short', 'path'), ('d1', 'unsigned long', 'position')], []),
    ('I$Read', 0x89, 'Read bytes',
     [('d0', 'unsigned short', 'path'), ('d1', 'unsigned long', 'count'),
      ('a0', 'void *', 'buffer')],
     [('d1', 'unsigned long', 'done')]),
    ('I$Write', 0x8A, 'Write bytes',
     [('d0', 'unsigned short', 'path'), ('d1', 'unsigned long', 'count'),
      ('a0', 'const void *', 'buffer')],
     [('d1', 'unsigned long', 'done')]),
    ('I$ReadLn', 0x8B, 'Read a line (to a carriage return), with editing on terminals',
     [('d0', 'unsigned short', 'path'), ('d1', 'unsigned long', 'count'),
      ('a0', 'void *', 'buffer')],
     [('d1', 'unsigned long', 'done')]),
    ('I$WritLn', 0x8C, 'Write a line (to a carriage return)',
     [('d0', 'unsigned short', 'path'), ('d1', 'unsigned long', 'count'),
      ('a0', 'const void *', 'buffer')],
     [('d1', 'unsigned long', 'done')]),
    ('I$Close', 0x8F, 'Close a path',
     [('d0', 'unsigned short', 'path')], []),
]


# Returns the C name os9_<call> of F$Call or I$Call.
def c_name(name):
    """os9_<call> from F$Call or I$Call."""
    return 'os9_' + name.split('$')[1].lower()


# Returns the C inline function for one system call.
def gen_call(name, code, summary, ins, outs):
    """The C function for one system call."""
    params = ['%s%s%s' % (t, '' if t.endswith('*') else ' ', n) for _, t, n in ins]
    params += ['%s%s*%s' % (t, '' if t.endswith('*') else ' ', n + ('_out' if any(n == i[2] for i in ins) else ''))
               for _, t, n in outs]
    out_names = [n + ('_out' if any(n == i[2] for i in ins) else '') for _, _, n in outs]
    regs = sorted({r for r, _, _ in ins} | {r for r, _, _ in outs} | {'d1'})
    lines = ['/* %s: %s. */' % (name, summary),
             'static __inline__ int',
             '%s(%s)' % (c_name(name), ', '.join(params) or 'void'),
             '{']
    for r in regs:
        init = next(('(unsigned long)(%s)' % n for rr, _, n in ins if rr == r), '0')
        if r.startswith('a') and init != '0':
            init = '(unsigned long)(%s)' % next(n for rr, _, n in ins if rr == r)
        lines.append('    register unsigned long __%s __asm__("%s") = %s;' % (r, r, init))
    lines.append('    unsigned char __cs;')
    ops = ', '.join('"+r"(__%s)' % r for r in regs)
    lines.append('    __asm__ __volatile__("trap #0\\n\\t.short 0x%02X\\n\\tscs %%%d"' % (code, len(regs)))
    lines.append('                         : %s, "=d"(__cs)' % ops)
    lines.append('                         :')
    lines.append('                         : "cc", "memory");')
    lines.append('    if (__cs)')
    lines.append('        return (unsigned short)__d1;')
    for (r, t, _), n in zip(outs, out_names):
        lines.append('    if (%s)' % n)
        lines.append('        *%s = (%s)__%s;' % (n, t, r))
    lines.append('    return 0;')
    lines.append('}')
    return '\n'.join(lines)


# Writes the header to stdout (redirect it to include/os9calls.h).
def main():
    """Write the header to stdout."""
    out = sys.stdout
    out.write('''/*
 * os9calls.h - inline functions for the OS-9/68K system calls.
 *
 * Generated by tools/gen-os9.py from the register conventions in the OS-9
 * Technical Manual (version 2.4). Do not edit.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 *
 * Each function returns 0, or the OS-9 error code (E_*) when the call sets
 * the carry flag. Each output pointer can be NULL.
 */

#ifndef _OS9CALLS_H
#define _OS9CALLS_H

''')
    for name, code, *_ in CALLS:
        out.write('#define %-10s 0x%02X\n' % (name.replace('$', '_'), code))
    out.write('#define I_GetStt   0x8D\n#define I_SetStt   0x8E\n')
    out.write('#define F_Icpt     0x09\n#define F_RTE      0x1E\n')
    out.write('#define F_Event    0x53\n#define F_Alarm    0x56\n\n')
    for c in CALLS:
        out.write(gen_call(*c) + '\n\n')
    out.write('#endif /* _OS9CALLS_H */\n')


if __name__ == '__main__':
    main()
