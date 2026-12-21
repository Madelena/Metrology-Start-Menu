// =============================================================================
// TEXT TESTS
// =============================================================================
// Pins the mod's HTML, feed date and Markdown parsers as they behave today;
// included by run.cpp.


// SPAN SHOWER
// Shows runs of note text as "[text]", "[text:B]", "[text:I]" or "[text:BI]".
static std::wstring ShowSpans(std::vector<NoteSpan> const& spans) {
    std::wstring s;
    for (auto const& span : spans) {
        s += L"[" + span.text;
        if (span.bold || span.italic) s += L":";
        if (span.bold) s += L"B";
        if (span.italic) s += L"I";
        s += L"]";
    }
    return s;
}


// NOTE SHOWER
// Shows a parsed note a line a row: kind, indent, then "x" when done, "g"
// after a gap, any marker, and the line's spans (ShowSpans).
static std::wstring ShowNote(Note const& note) {
    constexpr wchar_t const* kKinds[] = {L"text", L"heading", L"bullet", L"number",
                                         L"task", L"quote", L"code"};
    std::wstring s;
    for (auto const& line : note.lines) {
        s += kKinds[line.kind] + std::to_wstring(line.indent);
        if (line.done) s += L"x";
        if (line.gap) s += L"g";
        s += L" " + line.marker + ShowSpans(line.spans) + L"\n";
    }
    return s;
}


// TRIM TEST
// Checks that Trim drops spaces, tabs and line breaks from both ends only.
TEST(Trim_DropsOuterWhitespace) {
    CHECK_EQ(Trim(L"  a b\t\r\n"), L"a b");
    CHECK_EQ(Trim(L" \t\r\n"), L"");
    CHECK_EQ(Trim(L""), L"");
    // A no-break space is not one of its spaces.
    CHECK_EQ(Trim(L"\u00A0a"), L"\u00A0a");
}


// STRIP TAGS TEST
// Checks that StripTags leaves a space for a block tag and nothing for an
// inline one, and drops comments, scripts and styles whole.
TEST(StripTags_TagsCommentsAndScripts) {
    CHECK_EQ(StripTags(L"<p>Hello <b>world</b></p>"), L" Hello world ");
    CHECK_EQ(StripTags(L"a<br>b<BR/>c"), L"a b c");
    CHECK_EQ(StripTags(L"<a href=\"x\">link</a>"), L"link");
    CHECK_EQ(StripTags(L"x<!-- note -->y"), L"x y");
    CHECK_EQ(StripTags(L"<script>alert(1)</script>after"), L" after");
    CHECK_EQ(StripTags(L"<STYLE>p{}</STYLE>after"), L" after");
    CHECK_EQ(StripTags(L"<?xml version=\"1.0\"?>x"), L" x");
    CHECK_EQ(StripTags(L""), L"");
}


// STRIP TAGS EDGE TEST
// Checks what StripTags does with text that only looks like a tag, and with
// tags, comments and scripts that never close.
TEST(StripTags_UnclosedAndLookalikes) {
    CHECK_EQ(StripTags(L"1 < 2 > 1"), L"1 < 2 > 1");
    CHECK_EQ(StripTags(L"a <b"), L"a <b");
    CHECK_EQ(StripTags(L"a<5>b"), L"a<5>b");
    CHECK_EQ(StripTags(L"a<!-- never closed"), L"a<!-- never closed");
    // With a ">" anywhere later, an unclosed comment takes the rest.
    CHECK_EQ(StripTags(L"a<!-- b > c"), L"a ");
    CHECK_EQ(StripTags(L"<script>never closed"), L" ");
    // A script's end is searched as text, so one inside a string ends it.
    CHECK_EQ(StripTags(L"<script>s='</script>';</script>z"), L" '; z");
}


// DECODE ENTITIES TEST
// Checks the named and numeric entities DecodeEntities knows, with a
// no-break space decoded to a plain one.
TEST(DecodeEntities_NamedAndNumeric) {
    CHECK_EQ(DecodeEntities(L"Tom &amp; Jerry &lt;3 &quot;x&quot; &apos;y&apos;"),
             L"Tom & Jerry <3 \"x\" 'y'");
    CHECK_EQ(DecodeEntities(L"&#65;&#x42;&#X43;"), L"ABC");
    CHECK_EQ(DecodeEntities(L"a&nbsp;b&#160;c&#xA0;d"), L"a b c d");
    CHECK_EQ(DecodeEntities(L"&hellip;&mdash;&rsquo;&copy;"),
             L"\u2026\u2014\u2019\u00A9");
    CHECK_EQ(DecodeEntities(L"&#128512;&#x1F600;"), L"\U0001F600\U0001F600");
    // One pass only, so a double-escaped entity comes out single-escaped.
    CHECK_EQ(DecodeEntities(L"&amp;lt;"), L"&lt;");
}


// DECODE ENTITIES EDGE TEST
// Checks that DecodeEntities leaves alone what it does not know: unknown and
// upper case names, bad or out of range numbers and a lone "&".
TEST(DecodeEntities_LeavesUnknownAlone) {
    CHECK_EQ(DecodeEntities(L"AT&T; R&D; &unknown; &AMP; &eacute;"),
             L"AT&T; R&D; &unknown; &AMP; &eacute;");
    CHECK_EQ(DecodeEntities(L"a & b; c &"), L"a & b; c &");
    CHECK_EQ(DecodeEntities(L"&#;&#x;&#65x;&#-5;&#0;"), L"&#;&#x;&#65x;&#-5;&#0;");
    CHECK_EQ(DecodeEntities(L"&#xD800;&#x110000;&#1114112;"),
             L"&#xD800;&#x110000;&#1114112;");
    // A ";" more than ten characters on belongs to no entity.
    CHECK_EQ(DecodeEntities(L"&aaaaaaaaaaaa;"), L"&aaaaaaaaaaaa;");
}


// UNCLOSED INPUT TEST
// Checks that StripTags and DecodeEntities leave 2000 unclosed tags and lone
// ampersands as they are.
//
// TODO: #75 makes both linear; this then grows to its 4 MB input with a
// timing bound, which today's rescans would hold for minutes.
TEST(StripTags_DecodeEntities_UnclosedRuns) {
    std::wstring tags, amps;
    for (int i = 0; i < 2000; i++) {
        tags += L"<a ";
        amps += L"& ";
    }
    CHECK_EQ(StripTags(tags), tags);
    CHECK_EQ(DecodeEntities(amps), amps);
}


// HTML TO TEXT TEST
// Checks that HtmlToText strips, decodes, collapses whitespace and unwraps a
// double-escaped description.
TEST(HtmlToText_PlainAndDoubleEscaped) {
    CHECK_EQ(HtmlToText(L"<p>Tom &amp; Jerry</p>\n\n<p>next&nbsp; line</p>"),
             L"Tom & Jerry next line");
    CHECK_EQ(HtmlToText(L"&lt;p&gt;Hi&lt;/p&gt; &amp;amp; bye"), L"Hi & bye");
    CHECK_EQ(HtmlToText(L"  \t "), L"");
}


// FEED DATE TEST
// Checks FeedDate on the RSS and Atom date shapes feeds use, among them both
// examples in its header.
TEST(FeedDate_RssAndAtomShapes) {
    constexpr int64_t kFivePm = 1733850000;  // 2024-12-10T17:00:00Z
    CHECK_EQ(FeedDate(L"Tue, 10 Dec 2024 18:00:00 +0100"), kFivePm);
    CHECK_EQ(FeedDate(L"2024-12-10T17:00:00Z"), kFivePm);
    CHECK_EQ(FeedDate(L"2024-12-10T18:00:00+01:00"), kFivePm);
    CHECK_EQ(FeedDate(L"2024-12-10T12:00:00-05:00"), kFivePm);
    CHECK_EQ(FeedDate(L"2024-12-10T17:00:00.123Z"), kFivePm);
    CHECK_EQ(FeedDate(L"10 Dec 2024 18:00 +0100"), kFivePm);
    CHECK_EQ(FeedDate(L"10 December 2024 17:00:00 GMT"), kFivePm);
    CHECK_EQ(FeedDate(L"Tue, 10-Dec-2024 17:00:00 GMT"), kFivePm);
    CHECK_EQ(FeedDate(L"10 Dec 24 17:00:00 GMT"), kFivePm);
    CHECK_EQ(FeedDate(L"2024-12-10"), kFivePm - 17 * 3600);
    CHECK_EQ(FeedDate(L"1 Jan 1970 00:00:00 GMT"), 0);
    CHECK_EQ(FeedDate(L"29 Feb 2024 00:00:00 GMT"), 1709164800);
}


// FEED DATE EDGE TEST
// Checks the dates FeedDate cannot read, and those it reads loosely.
TEST(FeedDate_UnreadableAndLoose) {
    CHECK_EQ(FeedDate(L""), 0);
    CHECK_EQ(FeedDate(L"yesterday"), 0);
    CHECK_EQ(FeedDate(L"10 Ara 2024 17:00:00 GMT"), 0);
    CHECK_EQ(FeedDate(L"0 Dec 2024 17:00:00 GMT"), 0);
    CHECK_EQ(FeedDate(L"2024-13-10T17:00:00Z"), 0);
    // Month first, as in US prose, is not understood.
    CHECK_EQ(FeedDate(L"Dec 10, 2024 17:00:00"), 0);
    // A named zone counts as UTC, as the header says.
    CHECK_EQ(FeedDate(L"Tue, 10 Dec 2024 12:00:00 EST"), 1733832000);
    // The day of the month is not checked against the month's length.
    CHECK_EQ(FeedDate(L"32 Dec 2024 00:00:00 GMT"), 1735689600);
}


// PARSE INLINE TEST
// Checks ParseInline's bold and italic runs, among them its header's example.
TEST(ParseInline_Emphasis) {
    CHECK_EQ(ShowSpans(ParseInline(L"a **b** _c_ `*d*`")),
             L"[a ][b:B][ ][c:I][ *d*]");
    CHECK_EQ(ShowSpans(ParseInline(L"***both***")), L"[both:BI]");
    CHECK_EQ(ShowSpans(ParseInline(L"**a *b* c**")), L"[a :B][b:BI][ c:B]");
    CHECK_EQ(ShowSpans(ParseInline(L"_a_ and __b__")), L"[a:I][ and ][b:B]");
    CHECK_EQ(ShowSpans(ParseInline(L"a*b*c")), L"[a][b:I][c]");
    CHECK_EQ(ShowSpans(ParseInline(L"")), L"");
}


// PARSE INLINE LITERAL TEST
// Checks what ParseInline keeps as text: unclosed marks, escapes, code spans
// and underscores inside a word; and that strike and highlight marks go.
TEST(ParseInline_LiteralsAndDroppedMarks) {
    CHECK_EQ(ShowSpans(ParseInline(L"snake_case_name")), L"[snake_case_name]");
    CHECK_EQ(ShowSpans(ParseInline(L"**unclosed")), L"[**unclosed]");
    CHECK_EQ(ShowSpans(ParseInline(L"* not open *")), L"[* not open *]");
    CHECK_EQ(ShowSpans(ParseInline(L"\\*not\\* \\a")), L"[*not* \\a]");
    CHECK_EQ(ShowSpans(ParseInline(L"``a`b`` `open")), L"[a`b `open]");
    CHECK_EQ(ShowSpans(ParseInline(L"~~gone~~ ==hi== a ~~ b")), L"[gone hi a ~~ b]");
}


// SIMPLIFY LINKS TEST
// Checks SimplifyLinks' header example and its wikilink forms.
TEST(SimplifyLinks_LinksEmbedsAndComments) {
    CHECK_EQ(SimplifyLinks(
                 L"See ![[a.png]][[Daily|today]] and [site](https://x.y) %%hi%%"),
             L"See today and site ");
    CHECK_EQ(SimplifyLinks(L"[[Note#Heading]] [[#Top]] [[Plain]]"),
             L"Note > Heading Top Plain");
    CHECK_EQ(SimplifyLinks(L"![alt](pic.png) [not a link] [[open"),
             L" [not a link] [[open");
}


// PARSE NOTE TEST
// Checks every line kind ParseNote makes, and what it drops: front matter,
// headings, rules, embeds and code fences.
TEST(ParseNote_LineKinds) {
    Note note = ParseNote(L"---\r\n"
                          L"tags: x\r\n"
                          L"---\r\n"
                          L"# Heading dropped\r\n"
                          L"\r\n"
                          L"Plain **bold** text\r\n"
                          L"- bullet one\r\n"
                          L"  - nested [link](http://x.y)\r\n"
                          L"\t\t* tabbed\r\n"
                          L"- [ ] todo\r\n"
                          L"- [x] done\r\n"
                          L"- [ ]\r\n"
                          L"\r\n"
                          L"1. first\r\n"
                          L"2) second\r\n"
                          L"> quote\r\n"
                          L"> [!warning]- Careful\r\n"
                          L"> [!note]\r\n"
                          L"***\r\n"
                          L"```cpp\r\n"
                          L"int x = 1;\r\n"
                          L"```\r\n"
                          L"![[image.png]]\r\n"
                          L"#hashtag stays",
                          L"File name");
    CHECK_EQ(note.title, L"File name");
    CHECK_EQ(ShowNote(note), L"text0 [Plain ][bold:B][ text]\n"
                             L"bullet0 [bullet one]\n"
                             L"bullet1 [nested link]\n"
                             L"bullet2 [tabbed]\n"
                             L"task0 [todo]\n"
                             L"task0x [done]\n"
                             L"task0 \n"
                             L"number0g 1.[first]\n"
                             L"number0 2.[second]\n"
                             L"quote0 [quote]\n"
                             L"quote0 [Careful:B]\n"
                             L"quote0 [Note:B]\n"
                             L"code0 [int x = 1;]\n"
                             L"text0 [#hashtag stays]\n");
}


// PARSE NOTE EDGE TEST
// Checks ParseNote's line cap, unclosed front matter and an empty note.
TEST(ParseNote_CapAndEdges) {
    std::wstring many;
    for (int i = 0; i < 50; i++) many += L"line\n";
    CHECK_EQ(ParseNote(many, L"n").lines.size(), kNoteLinesMax);
    // Front matter that never closes is read as the note: a rule, then text.
    CHECK_EQ(ShowNote(ParseNote(L"---\ntitle: x", L"n")), L"text0 [title: x]\n");
    CHECK_EQ(ShowNote(ParseNote(L"", L"n")), L"");
    // An indented paragraph is not a list item, so it keeps no indent.
    CHECK_EQ(ShowNote(ParseNote(L"    deep", L"n")), L"text0 [deep]\n");
}


// READ TAG ATTRS TEST
// Checks ReadTagAttrs on quoted, unquoted and valueless attributes, and that
// it returns where the tag ends.
TEST(ReadTagAttrs_QuotedBareAndEmpty) {
    std::wstring html = L"<link rel=\"icon\" HREF='/a.png' sizes=32x32 data-x "
                        L"crossorigin = \"anonymous\"/>rest";
    std::map<std::wstring, std::wstring> attrs;
    size_t end = ReadTagAttrs(html, 5, attrs);
    CHECK_EQ(html.substr(end), L"rest");
    CHECK_EQ(attrs.size(), 5u);
    CHECK_EQ(attrs[L"rel"], L"icon");
    CHECK_EQ(attrs[L"href"], L"/a.png");
    CHECK_EQ(attrs[L"sizes"], L"32x32");
    CHECK_EQ(attrs.count(L"data-x"), 1u);
    CHECK_EQ(attrs[L"data-x"], L"");
    CHECK_EQ(attrs[L"crossorigin"], L"anonymous");
}


// READ TAG ATTRS EDGE TEST
// Checks ReadTagAttrs on a repeated attribute, an unclosed tag and value, a
// bare value before "/>" and a stray "=".
TEST(ReadTagAttrs_RepeatsAndMalformed) {
    std::map<std::wstring, std::wstring> attrs;
    std::wstring html = L"<a href=\"1\" href=\"2\">";
    CHECK_EQ(ReadTagAttrs(html, 2, attrs), html.size());
    CHECK_EQ(attrs[L"href"], L"1");

    attrs.clear();
    html = L"<a href=\"x";
    CHECK_EQ(ReadTagAttrs(html, 2, attrs), html.size());
    CHECK_EQ(attrs[L"href"], L"x");

    // An unquoted value runs to a space or ">", so it takes in the slash.
    attrs.clear();
    html = L"<img src=a.png/>";
    CHECK_EQ(ReadTagAttrs(html, 4, attrs), html.size());
    CHECK_EQ(attrs[L"src"], L"a.png/");

    // A stray "=" becomes an attribute with an empty name.
    attrs.clear();
    html = L"<a = b c>";
    CHECK_EQ(ReadTagAttrs(html, 2, attrs), html.size());
    CHECK_EQ(attrs.size(), 2u);
    CHECK_EQ(attrs[L""], L"b");
    CHECK_EQ(attrs.count(L"c"), 1u);
}


// ICON SIDE TEST
// Checks IconSide on the `sizes` values pages use.
TEST(IconSide_LargestSide) {
    CHECK_EQ(IconSide(L"16x16 32x32"), 32);
    CHECK_EQ(IconSide(L"512X512"), 512);
    CHECK_EQ(IconSide(L"any"), 0);
    CHECK_EQ(IconSide(L""), 0);
    CHECK_EQ(IconSide(L"9999x9999"), 4096);
}
