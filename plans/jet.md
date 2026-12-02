# XP's database components: Jet 4.0 and ADO

Status: **installed on the EeePC** (2026-12-02, `setup.sh --media`, repo 353d159): all libraries registered, `tests/jet.c`
passes there. **Waiting for the user to log on and start "Auftrag & Rechnung 2006"**; then check it no longer spins, and take
the showcase picture.

## Why

DATA BECKER "Auftrag & Rechnung 2006" (`dbaur.exe`, Visual Basic 6) hung on the EeePC (2026-12-02): a NULL ADO Recordset and a
loop that ignores the faults (one every 8 ms). It opens `Provider=Microsoft.Jet.OLEDB.4.0`, which the prefix does not have:
Wine ships no Jet, and its `msado15`/`oledb32` are very incomplete. XP includes Jet and ADO (MDAC 2.8), and programs of that
time expect them. So the prefix gets XP's own, from the user's CD, unmodified.

## Design

- `extract/extract.py`: a new group `data` (assets/data). Older installs get it from `setup.sh --media` (`--missing`).
- `prefix/extras.py`: copies the files where XP's `MDAC.INF` puts them (Jet in the system directory), registers what XP's
  setup registers (`MDAC.INF` and `SYSSETUP.INF` RegisterDlls), sets `native,builtin` for the four names Wine also has
  (`msado15`, `oledb32`, `msdaps`, `msdasql`). 32-bit only; 64-bit programs keep Wine's.
- Left out: ODBC stays Wine's (`odbc32` goes to unixODBC), SQL Server and Oracle providers, RDS server parts, SOAP.
- A probe, `tests/jet.c`: creates an `.mdb` with ADOX, writes and reads rows through ADO.

## Tasks

| # | Task | Status |
|---|---|---|
| 1 | Extraction group `data` | done 2026-12-02: 52 files, none missing from the English XP SP3 CD |
| 2 | Prefix step in `extras.py` (VERSION 27) | done 2026-12-02 |
| 3 | Probe `tests/jet.c` and bench check | done 2026-12-02 (bench) |
| 4 | EeePC: `setup.sh`, check `dbaur.exe`, LOG.md | in progress: installed 2026-12-02 (EeePC), the program not yet tried |
| 5 | Showcase picture (from the EeePC) | docs done |

## As built

- The libraries are registered by their `C:` paths. By `Z:` paths, `oledb32.dll` and `dao360.dll` failed to register
  (regsvr32 code 5), and the registry would have kept the Linux checkout's path.
- `dao360.dll` looks for `dao2535.tlb`, which XP's CD does not have; it registers all the same.
- 12 MB in assets and again in the prefix.
- On the EeePC the program's own `data.mdb` answers the probe's `--read` with "Not a valid password": Jet reads it, the
  password is the program's.
- Not tried: a 64-bit program (keeps Wine's ADO), German XP media, `.xls`/text files through Jet's other engines.
