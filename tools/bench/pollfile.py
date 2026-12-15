"""Usage: python3 tools/bench/pollfile.py PATH SECONDS
Each distinct content PATH had over SECONDS, in order, with how often it was seen; polls every 2 ms (by inode and mtime),
so it needs no inotify instance (the bench's host often has none left). Shows whether an IPC file is rewritten with the
same contents, e.g. frames.tsv while a window moves."""
import os, sys, time

path, secs = sys.argv[1], float(sys.argv[2])
last, seen, order, changes, end = None, {}, [], 0, time.time() + secs
while time.time() < end:
    try:
        st = os.stat(path)
        if (st.st_ino, st.st_mtime_ns) != last:
            last = (st.st_ino, st.st_mtime_ns)
            changes += 1
            text = open(path).read()
            if text not in seen:
                seen[text] = 0
                order.append(text)
            seen[text] += 1
    except OSError:
        pass
    time.sleep(0.002)
print(os.path.basename(path), changes, 'changes seen,', len(order), 'distinct')
for text in order[:5]: print(' ', seen[text], repr(text))
