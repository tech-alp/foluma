# Third-party notices

The Apache License 2.0 in [LICENSE](LICENSE) covers Foluma's original
source code and documentation. Third-party materials retain their own
licenses; the root license does not relicense them. This document
describes the source repository, not a bundled binary distribution.

## Materials in this repository

| Material | Location | License and existing notice |
| --- | --- | --- |
| Inter Variable, version 4.001 | `apps/desktop/ui/fonts/InterVariable.ttf` | SIL Open Font License 1.1; [Inter notice](docs/licenses/Inter.txt) |
| Phosphor-derived icon artwork | `libs/editor/icons/` | MIT; [Phosphor notice](docs/licenses/Phosphor.txt) |

The three poster images in the [Qraft storyboard
example](examples/qraft-storyboard/README.md) are original rendered
fixtures made from the accompanying QML scenes, not third-party captures.

## Separately obtained dependencies

- **QuickQanava** is obtained by the optional Storyboard build at the
  revision pinned in [StoryboardQuickQanava.cmake](cmake/StoryboardQuickQanava.cmake).
  Its upstream BSD-style terms, including the non-endorsement condition,
  remain in [QuickQanava.txt](docs/licenses/QuickQanava.txt). Its included
  Bézier library has its own [MIT notice](docs/licenses/QuickQanava-bezier.txt).
  The build also installs both upstream license files. Neither library is
  relicensed by Foluma.
- **Qavsi Material3**, **Qavsi Icons**, and **QtToastify** are fetched at
  the revisions in [Qavsi.cmake](cmake/Qavsi.cmake) and
  [Toastify.cmake](cmake/Toastify.cmake). Their original implementations
  use MIT licenses. Their upstream notices also cover their own
  third-party resources, including Material Symbols and Phosphor fonts.
  Consult those projects' license and third-party notice files.
- **Sonnet** 6.33.0 and **QuaZip** 1.7.2 are optional, separately obtained
  dependencies resolved through Foluma's optional vcpkg overlay ports. The
  macOS build dynamically links their LGPL-2.1-or-later
  libraries; QuaZip also contains Minizip under zlib-family terms. Dictionary
  providers may have additional terms. See [optional tools](docs/optional-tools.md)
  for the upstream license references. Each overlay installs its upstream
  copyright and license files in the vcpkg package's share directory. These
  libraries and providers are not redistributed as part of this source repository.
- **Qt**, KDE Syntax Highlighting, Cforgo, vcpkg packages and test libraries
  are separate dependencies and retain their own license terms. The
  Qt-free core does not require Qt. No third-party SDK or prebuilt library
  is included in this source release.

Scrite is an architectural/workflow reference, not a dependency. Its GPLv3
source is not included in Foluma.

A binary distribution that bundles dependencies or resources must provide
the corresponding license texts and notices and meet the applicable
distribution conditions, including those of the selected Qt kit and any
LGPL libraries. The licensing of this source repository alone does not
establish compliance for a future binary bundle.
