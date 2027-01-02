# w4w

One Go binary for win4wine's tools. They were Python scripts once: each
subcommand took the place of one, with the same options and the same results
(exit status, installed files and registry contents). `w4w` with no argument
lists the subcommands.

    w4w/build.sh          builds CHECKOUT/.local/bin/w4w
    w4w/build.sh --path   the same, quietly, and prints the binary's path

Without Go but with Docker (LunaticOS's development machine), build.sh builds
in a Debian 13 container with Debian's golang-go (image win4wine-go:trixie).
scripts/setup.sh installs golang-go and always builds from this source: never
a downloaded binary.
To run the checks below there, in the same image (after a build.sh run made it):

    docker run --rm -e GOCACHE=/src/.local/go-cache/build -e GOTOOLCHAIN=local \
      -e CGO_ENABLED=0 -v "$PWD":/src -w /src/w4w win4wine-go:trixie \
      sh -c 'gofmt -l .; go vet ./... && go test ./...'

The packages' tests are Go tests (`go test ./...`, no Wine: the prefix code
runs a stand-in wine, internal/testkit). tests/ has the integration tests;
those of w4w run .local/bin/w4w (tests/lib/w4w.py builds it).

## Rules

- Go standard library only. Go 1.24 APIs only (go.mod says `go 1.24`), even
  when a newer toolchain is installed. Build with `GOTOOLCHAIN=local
  CGO_ENABLED=0` (build.sh does).
- It must build and run on linux amd64, 386 and arm64, from source with the
  user's own toolchain:
  - no `unsafe`, no assembly, no per-architecture files. Use the portable
    wrappers of the syscall package (syscall.Getxattr, syscall.Setxattr, ...)
    or a program (progress asks `stty` for the terminal). There is no
    `unsafe` anywhere in w4w; keep it that way.
  - `int` is 32 bits on 386. Use int64, uint32 or uint64 for values from
    binary formats (hive cells, PE headers and resources, ISO offsets, file
    sizes over 2 GB), for DWORD and QWORD registry values and for counts
    read from files. pe.Slice treats a negative bound as one that overflowed
    (past the end).
- Before each commit:

      gofmt -l .                       # prints nothing
      go vet ./... && go test ./...
      GOOS=linux GOARCH=386 go vet ./... && GOARCH=386 go build ./...
      GOOS=linux GOARCH=arm64 go vet ./... && GOARCH=arm64 go build ./...

  and run the tests at least once with a 386 binary (`GOARCH=386 go test
  ./...` runs on an amd64 host). A 386 binary outside CHECKOUT/.local/bin
  needs `W4W_ROOT=CHECKOUT`.
- Keep the behavior: the options, the exit statuses and the files and registry
  contents written. The wording of messages and the layout of JSON files may
  change. Check a change to the rest on real inputs (same files with cmp, the
  .reg text or `wine reg export` of the prefixes). On an error w4w prints one
  line, `w4w CMD: message`.
- No Microsoft data in the repository, test fixtures included: tests that
  need real files read the user's local media under .local/ (or a folder an
  environment variable names) and skip without it. testkit.VersionPE makes
  a PE file with a version resource in a given language, without data.

## Layout

    main.go                     the subcommand table (name, about, Main)
    internal/<name>/            one package per command or shared part
    internal/testkit/           for the tests: a stand-in wine, a PE file
    testdata/deccmp/            cp932/cp1252/UTF-8 decoding, for the codecs
    testdata/pixcmp/            pixbuf's pictures, to compare with GdkPixbuf

A command package has `func Main(args []string) int`; main.go runs it as
`exit.Run("w4w "+name, ...)`, which turns a panic into a message and a status (see
exit below). Packages other commands use (xpreg, registry, samefile, media,
hive, manifests, ...) export the functions they call.

## Shared helpers

- winerun runs Wine and other programs: `Run`, `Output` (`Opts`: Env, Check,
  Timeout, ...), `Env`, `EnvOr`, `WindowsPath`, `LoginName`, and `Root()`, the
  checkout: `$W4W_ROOT`, else two folders above the binary.
- exit: `exit.Fail(format, ...)` is a message and status 1, `exit.Code(n)` a
  status. Return `exit.Report(prog, err)` from Main, or panic with either from
  deep code. Any other panic is its message on stderr and status 1, so code
  may panic where it cannot go on.
- cli: the flag package, with options before, between or after the other
  arguments (`New`, `Choice`, `Parse`, `Fail`). Long options are written in full.
  `--help` prints to stdout, status 0; wrong arguments are a line of usage and
  a message on stderr, status 2.
- files: file tests, copies (`Copy`, `Clone` with times and attributes,
  `CopyTree`), sorted listings (`List`, `Glob`, `RGlob`), `Find` (without regard to
  case) and `Resolve`.
- jsonfile: reads and writes JSON files. Decode into a struct where the keys
  are known, into an `Object` where the others must be kept. Numbers in an
  `Object` are float64: use a struct with int64 for more than 53 bits.
- number: the numbers of INF files, manifests and .reg files.
- textenc: `Latin1`, `CP1252`, `CP932` (U+FFFD for bad data; the tables
  are the code page mappings, no Microsoft data), `Decode(data, name)`, UTF-8
  and UTF-16 (strict ones panic with a `*DecodeError`, the Replace ones do
  not), `WriteUTF16`, `Universal` (newlines) and `Lines`.
- omap: a map in the order of insertion, for anything that is printed or
  written in order. For lists that grow, store a pointer
  (`omap.Map[string, *[]string]`).
- xmltree: an XML document as a tree, names as "{namespace}local", UTF-16 too.
- pe (headers, sections, resources), hive (a reader of regf hives), xattr.
- samefile: whether a staged file is still its source's copy, remembered in the
  prefix's `.staged.json`; **call `samefile.Save()` before the command returns**.
  Prefixes in use have that file: keep its format, or every file is compared anew.
- daclbackup's file names a path that is not UTF-8 as `path_hex`. It still reads
  the backups of before 2027, where such a path has lone surrogates (`\udcXX`).
- extract: what the extraction shares with the other readers of the XP media.
  They take TMPDIR for their temporary folders.
- xputil: what the XP prefix commands (create, stage, extras, migrate, xp-prefix,
  pins) share. They call each other in-process.
- pixbuf: xp-prefix's wallpaper as GdkPixbuf made it: a JPEG decoder that
  gives libjpeg-turbo's pixels (islow IDCT, fancy upsampling), gdk-pixbuf's
  bilinear scaling and its BMP writer.
- The staged DLLs have mode 0600, as os.CreateTemp makes them.

## The order in extras

Each start of a program under Wine takes about half a second on the EeePC, a
new wineserver several, and an update of the prefix (`wineboot`) 85 s. So
extras (`apply` in `internal/extras`) keeps this order, and a new step goes
into the matching part:

1. `xpprefix.UpdatePrefix`: Wine's own files and classes, only if this Wine has
   not brought the prefix up to date yet. Whatever replaces those comes later.
2. All files, with the wineserver stopped (`copyFiles`, `IEFiles`).
3. One import of all .reg texts (`regedits`).
4. `Stage`, then the steps that run XP's programs, in one wineserver's life: DLLs
   register together (`xputil.RegisterDLLs`: one regsvr32, and one each only if
   that fails), shortcuts are saved together (`xpprefix.HoldShortcuts`).

The marker `.xp-extras` holds the version and the Wine build (its patches and the
time of its `wine.inf`, by which Wine decides to update a prefix) on its first line,
and a hash of our help pages on the second: if only that differs, `--if-needed`
copies files and starts no Wine.

## Pitfalls

- `textenc.Lines` ends a line at more than \n and \r (\v, \f, \x1c-\x1e, \x85,
  \u2028, \u2029), as INF files decoded as latin-1 need.
- media.ResourceIDs returns media.Named (-1) for a name. ResourcePayloads
  returns what it read so far together with an error.
- Root() depends on where the binary is; tests with a binary elsewhere set
  W4W_ROOT.
- `w4w hive-to-reg` stops (status 1, no output) on a SOFTWARE hive whose
  namespace keys lack a default or LocalizedString value, such as Windows 7's.
