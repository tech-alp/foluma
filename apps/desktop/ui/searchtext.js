.pragma library

// Text as search compares it. Lower case turns "İ" into "i" and a combining dot; without the dot,
// and with "ı" as "i", a query finds Turkish titles in every locale.
function key(text) {
    return text.toLowerCase().replace(/\u0307/g, "").replace(/ı/g, "i");
}
