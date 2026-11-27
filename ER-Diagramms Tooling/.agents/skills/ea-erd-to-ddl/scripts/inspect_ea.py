#!/usr/bin/env python3
"""List Chen ERDs and extract a chosen diagram from an EA SQLite repository."""

import argparse
from contextlib import closing
import json
from pathlib import Path
import sqlite3


DIAGRAMS = """
    SELECT d.Diagram_ID, d.Name, d.Diagram_Type, d.Stereotype, d.StyleEx,
           p.Name AS PackageName, d.ea_guid
    FROM t_diagram AS d
    LEFT JOIN t_package AS p ON p.Package_ID = d.Package_ID
"""
MEMBERS = "SELECT Object_ID FROM t_diagramobjects WHERE Diagram_ID = ?"


def rows(db, query, *parameters):
    return [dict(row) for row in db.execute(query, parameters)]


def list_diagrams(db):
    return rows(db, DIAGRAMS + """
        WHERE d.StyleEx LIKE '%MDGDgm=ERD_dp::%'
           OR EXISTS (
               SELECT 1 FROM t_diagramobjects AS membership
               JOIN t_object AS item ON item.Object_ID = membership.Object_ID
               WHERE membership.Diagram_ID = d.Diagram_ID
                 AND item.Stereotype = 'ERD_Entity' COLLATE NOCASE
           )
        ORDER BY p.Name, d.Name, d.Diagram_ID
    """)


def extract_diagram(db, diagram_id):
    diagram = rows(db, DIAGRAMS + " WHERE d.Diagram_ID = ?", diagram_id)
    if not diagram:
        raise ValueError("No diagram has the supplied ID.")

    elements = rows(db, f"""
        SELECT Object_ID, Name, Alias, Object_Type, Stereotype, ParentID, Note, ea_guid
        FROM t_object WHERE Object_ID IN ({MEMBERS}) ORDER BY Object_ID
    """, diagram_id)
    tags = rows(db, f"""
        SELECT Object_ID, Property, Value, Notes FROM t_objectproperties
        WHERE Object_ID IN ({MEMBERS}) ORDER BY Object_ID, Property, PropertyID
    """, diagram_id)
    attributes = rows(db, f"""
        SELECT ID, Object_ID, Name, Type, Stereotype, LowerBound, UpperBound,
               Length, Precision, Scale, "Default", Notes
        FROM t_attribute WHERE Object_ID IN ({MEMBERS}) ORDER BY Object_ID, Pos, ID
    """, diagram_id)
    attribute_tags = rows(db, f"""
        SELECT ElementID, Property, Value, Notes FROM t_attributetag
        WHERE ElementID IN (SELECT ID FROM t_attribute WHERE Object_ID IN ({MEMBERS}))
        ORDER BY ElementID, Property, PropertyID
    """, diagram_id)
    connectors = rows(db, f"""
        SELECT c.Connector_ID, c.Name, c.Connector_Type, c.Stereotype,
               c.Start_Object_ID, c.End_Object_ID, c.SourceRole, c.DestRole,
               c.SourceCard, c.DestCard, c.Notes, c.ea_guid, l.Hidden,
               start.Name AS StartName, finish.Name AS EndName
        FROM t_connector AS c
        LEFT JOIN t_diagramlinks AS l ON l.ConnectorID = c.Connector_ID AND l.DiagramID = ?
        LEFT JOIN t_object AS start ON start.Object_ID = c.Start_Object_ID
        LEFT JOIN t_object AS finish ON finish.Object_ID = c.End_Object_ID
        WHERE l.ConnectorID IS NOT NULL
           OR (c.Start_Object_ID IN ({MEMBERS}) AND c.End_Object_ID IN ({MEMBERS}))
        ORDER BY c.Connector_ID
    """, diagram_id, diagram_id, diagram_id)
    connector_tags = rows(db, f"""
        SELECT tag.ElementID, tag.Property, tag.Value, tag.Notes
        FROM t_connectortag AS tag
        JOIN t_connector AS c ON c.Connector_ID = tag.ElementID
        WHERE c.Connector_ID IN (
                SELECT ConnectorID FROM t_diagramlinks WHERE DiagramID = ?
              )
           OR (c.Start_Object_ID IN ({MEMBERS}) AND c.End_Object_ID IN ({MEMBERS}))
        ORDER BY tag.ElementID, tag.Property, tag.PropertyID
    """, diagram_id, diagram_id, diagram_id)
    return {
        "diagram": diagram[0],
        "elements": elements,
        "elementTags": tags,
        "attributes": attributes,
        "attributeTags": attribute_tags,
        "connectors": connectors,
        "connectorTags": connector_tags,
    }


def saved_repository(path):
    file = path.expanduser().resolve(strict=True)
    with file.open("rb") as stream:
        if stream.read(16) != b"SQLite format 3\x00":
            raise ValueError("Expected a SQLite repository. Use a saved QEA copy or a package export.")
    for suffix in ("-wal", "-journal"):
        sidecar = Path(str(file) + suffix)
        if sidecar.exists() and sidecar.stat().st_size:
            raise ValueError("Repository has a pending journal. Close Enterprise Architect or provide a saved copy.")
    return file


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("repository", type=Path)
    parser.add_argument("--diagram", type=int, metavar="ID")
    args = parser.parse_args()
    try:
        file = saved_repository(args.repository)
        with closing(sqlite3.connect(file.as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
            db.row_factory = sqlite3.Row
            db.execute("PRAGMA query_only = ON")
            db.execute("PRAGMA trusted_schema = OFF")
            result = list_diagrams(db) if args.diagram is None else extract_diagram(db, args.diagram)
        print(json.dumps(result, ensure_ascii=True, indent=2))
    except (OSError, ValueError, sqlite3.Error) as exc:
        parser.exit(1, f"Could not read Enterprise Architect repository: {exc}\n")


if __name__ == "__main__":
    main()
