# esh

A small Unix shell written in C, built to learn how shells work under the
hood: processes, file descriptors, pipes and signals.

It is not meant to replace bash. It handles the everyday basics and keeps the
code small enough to read in one sitting.

## Building

Requires gcc and make on Linux.

```sh
make
./build/esh
```

Object files and the binary go into `build/`. `make clean` removes it.

The default build uses AddressSanitizer and UBSan, so it is slower than a
release build but catches memory errors early.

## What it supports

- Running programs found in `PATH`
- Pipelines of any length: `ls -l | grep c | wc -l`
- Redirections: `<`, `>`, `>>`, also inside pipelines
- Operators without spaces: `ls>out.txt`, `cat<in|sort`
- Single and double quotes: `echo "a  b" 'c|d'`
- `$?` and environment variables: `echo $HOME "$?"`
  (expanded inside double quotes, left as is inside single quotes)
- Builtins: `cd [dir]`, `exit [n]`
- Ctrl+C stops the running command without killing the shell
- Ctrl+D exits

Exit codes follow the usual shell conventions: 127 for command not found, 126
for not executable, 128+N when a command is killed by signal N, and the last
command's status for a pipeline.

## How it works

Every line goes through three stages:

```
read_line -> tokenize -> parse_pipeline -> execute
```

- **lexer.c** reads a line and splits it into tokens. It handles quotes and
  `$` expansion while copying, so later stages never see quote characters.
- **parser.c** splits tokens on `|` and pulls redirections out of each
  command into a `struct command`.
- **exec.c** runs a single command or a pipeline. Pipes are created one at a
  time, so the shell only ever holds the read end of the previous pipe.
- **builtins.c** has `cd` and `exit`, which must run in the shell process
  itself.
- **main.c** has the read-eval loop and the SIGINT handler.

## Limitations

Things a real shell does that esh doesn't (yet):

- No `;`, `&&`, `||`
- No background jobs (`&`) or job control
- No globbing (`*.c`), no `2>` or `&>`
- No backslash escapes
- No word splitting: if `FOO="a b"`, then `$FOO` is one argument
- Builtins don't work inside a pipeline (`cd /tmp | ls`)
- A redirection without a command (`> file`) doesn't create the file
- No history or line editing
- Lines are limited to 1023 characters and 63 arguments
