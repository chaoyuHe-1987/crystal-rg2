# Bilingual runtime packaging

The x86-64 packages use engine 2.1.0-rc2 from the repository source ZIP. Packaging revision 3.1.0-rc2.3 supplies translated examples, manuals, optional tools and the English Windows viewer. The default viewer uses the original Chinese menus. Search parameters keep the same syntax across editions.

The release workflow builds Linux against musl and both Windows viewers using Zig 0.14.1. It checks the archives on Linux and Windows before creating the release. Each platform receives the corresponding upstream third-party notices. Website mappings are in website-cases.tsv. Extend examples.tsv for additional templates, update the two manuals and run the package checks before publishing a new revision.

To assemble an archive locally with an existing compiled binary:

```sh
python distribution/build_packages.py --source engine --binary build/rg2 --platform Linux-x86_64 --lang en --output dist
python distribution/check_package.py dist/*.tar.gz
```

Extract the source ZIP into engine first. For the English Windows viewer apply windows-en.patch to the extracted source before building. The release workflow contains the exact compiler commands. A native Windows desktop with OpenGL is required for the Windows package checks.

Run `python distribution/check_manual.py engine` to check coverage in the bilingual Markdown and packaged HTML manuals. To generate the single-file illustrated manuals for direct download, run `python distribution/standalone_manuals.py dist`.
