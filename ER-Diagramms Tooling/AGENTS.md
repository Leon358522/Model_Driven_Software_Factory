# Repository Guidelines

## Project Structure

- `specs/THRO_Students_and_Lecturers.qea` is the saved Sparx Enterprise Architect project containing the Chen ER diagram.
- `.agents/skills/ea-erd-to-ddl/SKILL.md` documents how to read the diagram and map its entities, keys, and relationships to SQL DDL.
- `.agents/skills/ea-erd-to-ddl/scripts/inspect_ea.py` is the read-only Python inspector for SQLite-backed Enterprise Architect projects. It uses only the Python standard library.

## Local Development and Testing

Run these commands from the workspace root. The first lists ER diagrams as JSON. The second extracts the included diagram, `Logical`, with its elements, attributes, connectors, and tags.

```sh
python3 .agents/skills/ea-erd-to-ddl/scripts/inspect_ea.py specs/THRO_Students_and_Lecturers.qea
python3 .agents/skills/ea-erd-to-ddl/scripts/inspect_ea.py specs/THRO_Students_and_Lecturers.qea --diagram 1
```

There is no build step or automated test suite. After changing the inspector, run both commands and compare the output with the diagram in Enterprise Architect. Check names, keys, and endpoint cardinalities. When a change affects input handling, also check that an invalid diagram ID produces an error and a nonzero exit status.

## Coding and Model Conventions

Use four-space indentation, `snake_case` for Python functions and variables, and uppercase names for module-level constants. Keep SQL parameters bound through SQLite placeholders and preserve the inspector’s read-only connection. Save and close the project in Enterprise Architect before inspecting it.

When deriving DDL, follow the mapping rules in the skill and use the selected diagram as the source for business rules. State the target database dialect and record unresolved modeling choices alongside the SQL.

## Commits and Reviews

This workspace has no Git history to establish a commit convention. When submitting changes through Git, use a short imperative summary, such as “Preserve connector roles in diagram output.” In the review description, identify the changed model or script, name the affected diagram, and report the validation you ran. Include a diagram screenshot when the change affects its visual layout.

## Model Reanalysis

Whenever the user asks to reanalyze the model, use the `ea-erd-to-ddl` skill and save the resulting Microsoft SQL Server DDL as a `.sql` file in this workspace root.
