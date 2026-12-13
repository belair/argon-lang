# GitHub Linguist support

Swan source files use the `.swan` extension. The repository includes a TextMate
grammar at `editors/swan.tmLanguage.json` with the canonical scope name
`source.swan`, and `.gitattributes` declares the intended Linguist language
override.

## Important limitation

Repository metadata cannot register a new language with GitHub. Linguist's
language registry and grammar allowlist are maintained in
[github-linguist/linguist](https://github.com/github-linguist/linguist). Until
that project accepts Swan and a Linguist release is deployed to GitHub.com,
GitHub may not recognize `.swan` as a language and the override above may not
produce an Swan language entry or syntax highlighting.

Linguist's published contribution policy requires substantial independent,
public GitHub usage for new extensions: at least 2,000 indexed files in the
last year for an extension used multiple times per repository (excluding
forks), plus reasonable distribution across unique repositories. The Swan
project must meet that threshold before a new-language contribution is
eligible. The threshold cannot be satisfied by adding sample files to this
repository or by generating copies.

## Upstream contribution checklist

When the usage requirement is met, submit a contribution to
[github-linguist/linguist](https://github.com/github-linguist/linguist) that:

1. Adds an alphabetized Swan entry to `lib/linguist/languages.yml` with
   `type: programming`, `ace_mode`, `extensions: [.swan]`,
   `tm_scope: source.swan`, and a suitable color.
2. Adds the TextMate grammar through Linguist's `script/add-grammar` workflow
   from an appropriately licensed upstream grammar source.
3. Adds representative, non-tutorial Swan sample files under
   `samples/Swan/`, with sample provenance and license stated in the PR.
4. Generates the language ID with `script/update-ids`; do not assign it
   manually.
5. Adds the required `test/test_blob.rb` coverage and runs Linguist's test
   suite and classifier validation.
6. Includes GitHub code-search evidence for the `.swan` extension,
   excluding forks, and demonstrates distribution across independent
   repositories.

Linguist's changes only reach GitHub.com after a Linguist release is deployed;
GitHub code search may update later than repository language statistics.

## References

- [Linguist contribution requirements](https://github.com/github-linguist/linguist/blob/main/CONTRIBUTING.md)
- [Linguist language registry](https://github.com/github-linguist/linguist/blob/main/lib/linguist/languages.yml)
- [Linguist troubleshooting](https://github.com/github-linguist/linguist/blob/main/docs/troubleshooting.md)
