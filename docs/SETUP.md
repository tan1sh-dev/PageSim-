# Setup guide

PageSim needs only a C compiler and `make`. It uses no external C libraries, and
the frontend has no build step.

## Windows

### 1. Install the compiler

If you use `winget`, run this in PowerShell:

```powershell
winget install --id BrechtSanders.WinLibs.POSIX.UCRT
```

This installs WinLibs, which contains both `gcc` and `mingw32-make`. Any other
MinGW-w64 package with these two programs also works.

Close PowerShell and open it again, then check:

```powershell
gcc --version
mingw32-make --version
```

### 2. Get the code

```powershell
git clone https://github.com/tan1sh-dev/PageSim-.git
cd PageSim-
```

Without Git, use **Code > Download ZIP** on the GitHub page, extract it, and open
PowerShell in the extracted folder.

### 3. Build

```powershell
mingw32-make
```

This creates `pagesim.exe` and `pagesim_tests.exe`. There should be no warnings.

### 4. Test

```powershell
.\pagesim_tests.exe
```

The last line should be:

```
226 checks passed, 0 failed
```

### 5. Run

```powershell
.\pagesim.exe serve
```

Open <http://127.0.0.1:8080> in a browser. Keep the terminal open while you use
the page, and press Ctrl+C to stop.

To use the console menu instead, run `.\pagesim.exe` with no arguments.

## Linux

A plain `make` fails, because `src/util/timer.c` uses a POSIX clock that
`-std=c11` hides. Build with GNU C11 instead:

```bash
make CFLAGS="-std=gnu11 -O2 -Wall -Wextra"
./pagesim_tests
./pagesim serve
```

With this option the program built, passed all 226 checks and served the web page
on Kali Linux with GCC 16.2. Windows is still the main platform, and macOS has
not been tested.

## Options

```
pagesim serve [port] [frontend-folder]
```

The default port is 8080 and the default folder is `frontend`, relative to where
you run the command. The server accepts connections only from your own computer.

## Common problems

| Problem | Solution |
|---|---|
| `gcc` or `mingw32-make` is not recognised | Open a new terminal. If it still fails, add the `mingw64\bin` folder of the compiler to `PATH` |
| `could not listen on 127.0.0.1:8080` | Another program uses the port. Run `.\pagesim.exe serve 9000` and open <http://127.0.0.1:9000> |
| The page opens but is not found (404) | Run the command from the project folder, so that `frontend` can be found |
| "The simulator backend is not running" | Start the server and reload the page. Opening `index.html` directly does not work |
| `Permission denied` when building | `pagesim.exe` is still running. Stop it with Ctrl+C and build again |
| `mingw32-make clean` fails because `rm` is missing | Delete `pagesim.exe` and `pagesim_tests.exe` by hand |
| The page font looks different | The font is loaded from Google Fonts. Without internet a system font is used, and everything still works |
