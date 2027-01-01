# Contributing

When contributing to this repository, please first discuss the change you wish to make via issue, email, or any other method with the owners of this repository before making a change.
Please note we have a [code of conduct](CODE_OF_CONDUCT.md), please follow it in all your interactions with the project.

## Issues and feature requests

You've found a bug in the source code, a mistake in the documentation or maybe you'd like a new feature? You can help us by submitting an issue on GitHub. Before you create an issue, make sure to search the issue archive -- your issue may have already been addressed!

Please try to create bug reports that are:

- _Reproducible._ Include steps to reproduce the problem.
- _Specific._ Include as much detail as possible: which version, what environment, etc.
- _Unique._ Do not duplicate existing opened issues.
- _Scoped to a Single Bug._ One bug per report.

**Even better: Submit a pull request with a fix or new feature!**

## Creating your contribution

- Fork the repository on GitHub
- Create a new branch from the branch you want to change (usually `main`), named after the issue:
  `GH-<issue number>-<short-description>`, with a short lower case description in English using `-`
  between words, for example `GH-100-better-hash`.
- Make your update to the code with commits with meaningful messages in English, using the form
  `<type>: <description>` or `<type>(<scope>): <description>`, for example `feat: add cdb merge command`
  or `fix(gsc): ignore the string header`. The usual types are `feat`, `fix`, `refactor`, `test`, `docs`,
  `ci`, `build` and `release`.
- Pull requests should be formatted using `cmake --build build --target format`, `clang-format` is required to format
- When a feature is added and doesn't require external data to work, it is suggested to write tests in `src/core/acts/tests`. Tests can be run using `acts test`
- Squash your commits if necessary
- Create a pull request to the original branch you created the branch