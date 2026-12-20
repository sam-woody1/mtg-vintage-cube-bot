FILES = {
'../tools/scryfall-cube.mjs': [
("""    if (entry.layout !== "normal") throw new Error(""","""    // A Class (layout "class") is one face: its levels are abilities written by hand.
    if (entry.layout !== "normal" && entry.layout !== "class") throw new Error("""),
("""handWrittenKeywords.add("replicate");
""","""handWrittenKeywords.add("replicate");
// Flurry is an ability word (Stage 7 part 4, lane L): its trigger is written by hand.
handWrittenKeywords.add("flurry");
"""),
],
}
