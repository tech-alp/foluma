# Optional native link previews

Foluma.LinkPreview is a Qt QML module, built when `FOLUMA_BUILD_QUICK=ON`
and `FOLUMA_BUILD_LINK_PREVIEW=ON` (the default for Quick builds). The
Qt-free SDK is unchanged. Embedding hosts can omit the module entirely.

The desktop normally opens an external-link confirmation when the user
control-clicks a Markdown hyperlink. **Load preview** is a separate action:
it retrieves page metadata, not the page itself as interactive content.
The existing **Open in browser** and **Cancel** decisions remain unchanged.

A host can also register the optional `foluma-link-preview` fenced block:

````markdown
```foluma-link-preview
https://doc.qt.io/qt-6/qtquick-index.html
```
````

In a C++ host add `foluma::links::blockSpec()` to the same Markdown registry
as its other extensions. Link the `Foluma::LinkPreview` and
`foluma_link_previewplugin` targets. For a QML host:

```qml
import Foluma.Editor
import Foluma.LinkPreview

DocumentView {
    views: [LinkPreviewBlock {}]
}
```

The native JSON block equivalent has type `foluma-link-preview` and a string
`properties.url`. Ordinary Markdown links are never rewritten or converted
to a card merely because a preview is requested. The optional fence uses the
same document session and native block registry as other extensions and falls
back to raw Markdown if the extension is absent. The card has no persistent
metadata field: previews neither edit the document nor create undo entries.

## Network and privacy contract

- No request on document open, delegate creation, hovering or external-link
  confirmation. Only the explicit load button initiates retrieval.
- Direct HTTP(S) GET to a vetted public address, no external metadata service,
  proxy, cookies, authentication, referrer or browser execution. Only default
  HTTP(S) ports and no URL credentials are accepted. Private, mapped-private,
  link-local, reserved and mixed public/private DNS answers fail closed.
  Each redirect is separately resolved and validated; HTTPS downgrades are
  rejected. Qt connects to the selected IP literal, with the original Host and
  TLS peer-verification name. TLS errors are never ignored, and connections
  are not reused across hostname requests.
- The optional cover is fetched only from the final page's same origin, with
  the same policy. Cross-site CDN/redirect covers, script-based metadata,
  non-HTML pages and authenticated/intranet sites are not supported. Only
  bounded PNG/JPEG/WebP decoding, followed by a re-encoded local PNG; no
  SVG, HTML, arbitrary QML, tracking embeds or remote Image source.
- Ten-second total deadline, 1 MiB HTML and 2 MiB image response limits,
  256 KiB metadata inspection, dimension/pixel limits and small encoded cover.
  Cancellation drops pending DNS/reply results. Cover failure leaves text.
  Unknown metadata falls back to the hostname or the original link.
- Per-provider in-process cache: at most eight successful previews, maximum
  15 minutes using a monotonic clock. No disk cache or metadata service; cache
  is lost when the provider is destroyed. The website will receive the URL
  explicitly requested, including its query, so do not preview secret links.
  The policy reduces SSRF risk but does not constitute a network sandbox.

The integration test uses ephemeral, short-lived localhost TLS certificates
from the openssl CLI when available (test-only, not an SDK dependency).
The application and system trust stores are unchanged.

Scrite's URL-attributes UI was an architectural reference; this implementation
uses the existing Foluma editor module and native Qt networking only. No Scrite
code, PHP endpoint or new third-party SDK is used.
