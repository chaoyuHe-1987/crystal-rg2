# Bilingual runtime packaging

The x86-64 packages use RG² 2.1.0-rc5. The source preparation step extracts the pinned rc2 base, overlays tracked engine updates, and adds the current manuals. The release also provides the fully assembled source ZIP.

The release workflow builds Linux against musl and both Windows viewers using Zig 0.14.1. It checks the archives on Linux and Windows before creating the release. Each platform receives the corresponding upstream third-party notices. Website mappings are in website-cases.tsv. Extend examples.tsv for additional templates, update the two manuals and run the package checks before publishing a new revision.

To assemble an archive locally with an existing compiled binary:

```sh
python distribution/build_packages.py --source engine --binary build/rg2 --platform Linux-x86_64 --lang en --output dist
python distribution/check_package.py dist/*.tar.gz
```

Run `python distribution/prepare_source.py engine` in a fresh checkout first. Pass `--language en` to prepare_source.py when building for English users on either OS. This applies both English patches before compilation. The release workflow contains the exact compiler commands. A native Windows desktop with OpenGL is required for the Windows package checks.

Run `python distribution/check_manual.py engine` to check coverage in the bilingual Markdown and packaged HTML manuals. To generate the single-file illustrated manuals for direct download, run `python distribution/standalone_manuals.py dist`.
