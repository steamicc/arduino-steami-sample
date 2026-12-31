# arduino-steami-sample

Arduino sketches for the [STeaMi](https://github.com/steamicc) board, in French.
They are the source of the sketches shown in the
[STeaMi wiki](https://github.com/steamicc/wiki_steami): every sketch is
compiled here with `arduino-cli`, and each release publishes the compiled
binaries as an archive that the wiki uses for its **Téléverser** (upload)
button.

## Layout

```text
examples/
  <page>/
    <example>/
      <example>.ino
```

- One folder per sketch; the `.ino` file has the name of its folder (an
  Arduino requirement).
- The wiki identifies a sketch as `page/example` (for example
  `io/leds-boutons`): both parts are in lower case kebab case, matching
  `^[a-z0-9]+(-[a-z0-9]+)*/[a-z0-9]+(-[a-z0-9]+)*$`. `page` is the last
  segment of the path of the wiki page that includes the sketch, `example` a
  short name that does not repeat the page.
- `modules/` holds the reference copy of the files shared by several sketches:
  each sketch keeps its own copy, updated by `scripts/sync-modules.py` (see
  [modules/README.md](modules/README.md)).
- `versions.json` is the single place that names the toolchain: STM32 core,
  board (FQBN), STM32duinoBLE, arduino-cli and STeaMi library versions.
  Nothing else in the repository repeats them. `epinglages.yml` pins each new
  release of STeaMi and what goes with it (`scripts/pin-steami.py`): the commit
  of its package in
  [arduino-steami](https://github.com/steamicc/arduino-steami), and the core,
  STM32duinoBLE and arduino-cli versions of the `outils.json` of
  [arduino-steami-lib](https://github.com/steamicc/arduino-steami-lib) at the
  same tag. The Arduino Library Manager lists a new version one to two hours
  after its release.

## Conventions

- Plain Arduino sketches with `setup()` and `loop()`; no PlatformIO project.
- Comments and messages may be in French, the language of the wiki.
- Use the STeaMi library headers (`#include <STeaMi.h>`, ...) for the
  sensors and the displays, and the board pin names (`LED_RED`, `A_BUTTON`,
  `SPEAKER`, ...) for the rest.
- A sketch must compile for the board named by `fqbn` in `versions.json`, with
  the versions listed there; the CI refuses the pull request otherwise.

## Compile locally

Requirements: [arduino-cli](https://arduino.github.io/arduino-cli/) on the
`PATH`, `git`, `python3`.

```bash
scripts/compile-examples.sh build/bins
```

The script installs the core and the libraries at the versions of
`versions.json` if needed (the libraries in `build/arduino`, not in your
sketchbook), compiles every sketch and copies each binary to
`build/bins/<page>/<example>.bin`. It does not stop at a failure: it names
each failing sketch (`FAIL page/example`) and exits non-zero at the end if any
of them failed.

To run the checks of the scripts, of the common modules and of the four long
recordings of `exao/` that have their own tests (g++ needed for the last two):

```bash
python3 -m pytest scripts/tests -q
```

The CI also checks the Python scripts with `ruff check .` (ruff 0.17.6).

## Releases

Each merge to `main` is released by
[semantic-release](https://semantic-release.gitbook.io/) from the
[Conventional Commits](https://www.conventionalcommits.org/) messages
(`feat` gives a minor version, `fix` a patch). The release `vX.Y.Z` carries
the asset `steami-exemples-vX.Y.Z.zip`: an `index.json` and one
`<page>/<example>.bin` per sketch, in the format of the
[arduino-steami-lib](https://github.com/steamicc/arduino-steami-lib) examples
archive. Releases are immutable: the archive is attached to a draft release,
checked, then the release is published.

Pull requests are squash-merged, so their title becomes the commit message
that semantic-release reads. The `pr-title` check (`scripts/check-pr-title.sh`)
expects `type(scope): Description.`: a type of `.releaserc.json`, an optional
lowercase scope, no `!`, a description that starts with an uppercase letter
and ends with a period, at most 100 characters.

## Funding

The development of this project was funded as part of the I-NOVMICRO #2 project.

> Opération soutenue par l'État dans le cadre de l'AMI Compétences et Métiers d'Avenir du Programme France 2030, opéré par la Caisse des Dépôts, avec le soutien de la Région Sud.

_Operation supported by the French State under the AMI Compétences et Métiers d'Avenir (Skills and Jobs of the Future) call of the France 2030 programme, operated by the Caisse des Dépôts, with the support of the Région Sud._

<p>
  <img src="https://raw.githubusercontent.com/steamicc/assets/main/financeurs/france-2030.png" alt="France 2030" height="80">
  <img src="https://raw.githubusercontent.com/steamicc/assets/main/financeurs/banque-des-territoires-caisse-des-depots.png" alt="Banque des Territoires – Caisse des Dépôts" height="80">
  <img src="https://raw.githubusercontent.com/steamicc/assets/main/financeurs/region-sud.png" alt="Région Sud" height="80">
  <img src="https://raw.githubusercontent.com/steamicc/assets/main/financeurs/campus-excellence-industrie-du-futur.png" alt="Campus d'excellence Industrie du Futur Sud" height="80">
</p>

## License

GPL-3.0, see [LICENSE](LICENSE). Sketches written in the wiki pages are
republished here under the same license.

## Credits

The `io/leds-boutons` and `io/melodie` sketches come from the pull
requests #3 and #4 by Aline Dumont.
