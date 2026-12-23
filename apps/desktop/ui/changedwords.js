.pragma library

// The words that differ between two texts, as [{ kind: "same" | "removed" | "added", text }].
function between(before, after) {
    const old = before.split(/(\s+)/).filter(word => word);
    const now = after.split(/(\s+)/).filter(word => word);
    // shortcut: compares every word with every word, so long texts are shown as replaced. Use Myers' diff
    // when whole sections are proposed often.
    if (old.length * now.length > 1000000)
        return parts([["removed", before], ["added", after]]);
    const lengths = Array.from({
        length: old.length + 1
    }, () => new Uint16Array(now.length + 1));
    for (let i = old.length - 1; i >= 0; --i)
        for (let j = now.length - 1; j >= 0; --j)
            lengths[i][j] = old[i] === now[j] ? lengths[i + 1][j + 1] + 1 : Math.max(lengths[i + 1][j], lengths[i][j + 1]);
    const steps = [];
    let i = 0;
    let j = 0;
    while (i < old.length || j < now.length) {
        if (i < old.length && j < now.length && old[i] === now[j]) {
            steps.push(["same", old[i]]);
            ++i;
            ++j;
        } else if (i < old.length && (j === now.length || lengths[i + 1][j] >= lengths[i][j + 1])) {
            steps.push(["removed", old[i++]]);
        } else {
            steps.push(["added", now[j++]]);
        }
    }
    return parts(steps);
}

// Joins the steps: a run of changed words shows what went away and then what came, not word by word.
function parts(steps) {
    const result = [];
    let removed = "";
    let added = "";
    const push = (kind, text) => {
        if (!text)
            return;
        const last = result[result.length - 1];
        if (last && last.kind === kind)
            last.text += text;
        else
            result.push({
                kind,
                text
            });
    };
    const flush = () => {
        // The space after the words belongs to neither side.
        const space = (added || removed).match(/\s*$/)[0];
        push("removed", removed.replace(/\s+$/, ""));
        if (removed.trim() && added.trim())
            push("same", " ");
        push("added", added.replace(/\s+$/, ""));
        push("same", space);
        removed = added = "";
    };
    steps.forEach(([kind, text], at) => {
        if (kind === "removed") {
            removed += text;
        } else if (kind === "added") {
            added += text;
        } else if (!text.trim() && (removed || added) && steps[at + 1] && steps[at + 1][0] !== "same") {
            if (removed)
                removed += text;
            if (added)
                added += text;
        } else {
            flush();
            push("same", text);
        }
    });
    flush();
    return result;
}
