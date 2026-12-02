# Repository Guidelines

## Project Structure and Module Organization

The Model-driven Software Factory repository is newly initialized. When adding the first modules, document where contributors can find source models, transformation or generator code, tests, and supporting assets. Identify which files contributors should edit directly and which are produced by generation. Include a small example model and its expected output when introducing the first generation workflow.

## Build, Test, and Development Commands

When introducing a toolchain, document its prerequisites and exact commands for setup, generation, build, and tests in `README.md`. Note the working directory for each command and where it writes output. Verify the documented sequence from a clean checkout so another contributor can reproduce it.

## Coding Style and Naming Conventions

Follow the conventions of the files you edit. When adding a language or model format, document its naming and indentation conventions and record any formatter or linter commands. Use descriptive names for models, transformations, and fixtures. Make changes in the source model or generator, then regenerate affected output through the documented workflow.

## Testing Guidelines

For a new transformation, add a small input fixture and verify the expected output. For a bug fix, include a case that reproduces the original failure. Name test cases for the behavior they verify. Record the checks you ran and their results in the pull request.

## Commit and Pull Request Guidelines

Use a short, imperative commit subject, such as `Add a sample model`. Keep each commit focused on one change. In a pull request, explain what changed, link any related issue, and describe how reviewers can verify the result. Include a representative output diff when a change affects generation.
