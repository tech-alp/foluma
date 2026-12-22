.pragma library

// The lines that differ between two texts, without the equal lines at the start and the end.
function between(before, after) {
    const old = before.replace(/\s+$/, "").split(/\r?\n/);
    const now = after.replace(/\s+$/, "").split(/\r?\n/);
    let start = 0;
    while (start < old.length && start < now.length && old[start] === now[start])
        ++start;
    let end = 0;
    while (end < old.length - start && end < now.length - start && old[old.length - 1 - end] === now[now.length - 1 - end])
        ++end;
    const text = lines => lines.slice(start, lines.length - end).filter(line => line.trim()).join("\n");
    return {
        removed: text(old),
        added: text(now)
    };
}
