#!/usr/bin/env python3
"""Read explicit functional dependencies from an Enterprise Architect Chen ERD."""

import argparse
from contextlib import closing
import json
from pathlib import Path
import runpy
import sqlite3


def collect(model, directions):
    attributes = {}
    text_elements = {}
    for element in model["elements"]:
        identity = element["Object_ID"]
        reference = {"id": identity, "name": element["Name"], "guid": element["ea_guid"]}
        if (element["Stereotype"] or "").casefold() == "erd_attribute":
            attributes[identity] = reference
        elif (element.get("Object_Type") or "").casefold() == "text":
            text_elements[identity] = reference

    dependencies = []
    ambiguous = []
    groups = {}
    for link in model["connectors"]:
        if (link["Connector_Type"] or "").casefold() != "dependency" or link["Hidden"]:
            continue
        start, end = link["Start_Object_ID"], link["End_Object_ID"]
        direct = start in attributes and end in attributes
        if direct:
            group = None
        elif start in attributes and end in text_elements:
            group = end
        elif start in text_elements and end in attributes:
            group = start
        else:
            continue

        identity = link["Connector_ID"]
        direction = directions.get(identity)
        if direction == "Destination -> Source":
            start, end = end, start
        elif direction != "Source -> Destination":
            if direct:
                ambiguous.append({
                    "connector": identity,
                    "direction": direction,
                    "endpoints": [attributes[start], attributes[end]],
                })
            else:
                groups.setdefault(group, []).append((identity, None, None))
            continue

        if direct:
            dependencies.append({
                "connector": identity,
                "determinant": attributes[start],
                "dependent": attributes[end],
            })
        else:
            groups.setdefault(group, []).append((identity, start, end))

    composite_dependencies = []
    for text_id, arrows in groups.items():
        incoming = [(identity, start) for identity, start, end in arrows if end == text_id]
        outgoing = [(identity, end) for identity, start, end in arrows if start == text_id]
        determinant_ids = {start for _, start in incoming}
        text_reference = text_elements[text_id]
        if (
            len(incoming) + len(outgoing) != len(arrows)
            or len(determinant_ids) < 2
            or len(determinant_ids) != len(incoming)
            or not outgoing
        ):
            ambiguous.append({
                "textElement": text_reference,
                "connectors": [identity for identity, _, _ in arrows],
                "reason": "Expected distinct, directed inputs from at least two attributes and at least one directed attribute output.",
            })
            continue

        determinants = [attributes[identity] for identity in sorted(determinant_ids)]
        incoming_connectors = [identity for identity, _ in incoming]
        for connector, dependent in outgoing:
            composite_dependencies.append({
                "textElement": text_reference,
                "connectors": sorted([*incoming_connectors, connector]),
                "determinants": determinants,
                "dependent": attributes[dependent],
            })

    return {
        "diagram": model["diagram"],
        "dependencies": dependencies,
        "compositeDependencies": composite_dependencies,
        "ambiguous": ambiguous,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("repository", type=Path)
    parser.add_argument("--diagram", type=int, required=True, metavar="ID")
    args = parser.parse_args()
    reader = Path(__file__).resolve().parents[2] / "ea-erd-to-ddl" / "scripts" / "inspect_ea.py"
    try:
        helpers = runpy.run_path(str(reader))
        file = helpers["saved_repository"](args.repository)
        with closing(sqlite3.connect(file.as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
            db.row_factory = sqlite3.Row
            db.execute("PRAGMA query_only = ON")
            db.execute("PRAGMA trusted_schema = OFF")
            model = helpers["extract_diagram"](db, args.diagram)
            if "MDGDgm=ERD_dp::" not in (model["diagram"]["StyleEx"] or "") and not any(
                (element["Stereotype"] or "").casefold() == "erd_entity" for element in model["elements"]
            ):
                raise ValueError("The selected diagram does not appear to be a Chen ERD.")
            directions = dict(db.execute("""
                SELECT Connector_ID, Direction FROM t_connector WHERE Connector_Type = 'Dependency' COLLATE NOCASE
            """))
            print(json.dumps(collect(model, directions), ensure_ascii=True, indent=2))
    except (OSError, ValueError, KeyError, sqlite3.Error) as exc:
        parser.exit(1, f"Could not read functional dependencies: {exc}\n")


if __name__ == "__main__":
    main()
