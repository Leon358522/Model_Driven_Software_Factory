---
name: ea-functional-dependency-review
description: Review functional dependencies recorded as direct UML Dependency arrows or composite determinants grouped by a text element in this repository's Sparx Enterprise Architect models. Use to check modeled arrow directions, duplicate declarations, relation scope, whether entity tables satisfy Boyce-Codd normal form (BCNF), whether the diagram's primary key follows from the modeled dependencies, and how to address failed checks.
---

# Review functional dependencies in Enterprise Architect

Review the declarations in the saved EA model. A Dependency arrow from B to A declares B → A. Within the relevant relation, rows that agree on B must also agree on A.

## Source of truth and read-only boundary

The saved Enterprise Architect model is the single source of truth for modeled entities, attributes, keys, and functional dependencies. Base findings on that model. Report missing or ambiguous declarations and present possible corrections as proposals for the user.

Always open the model read-only. Never edit, save over, or write back to the EA project, including when a check fails or a correction appears obvious. Evaluate proposed changes hypothetically and reassess them only after the user supplies a revised saved model.

## Read the declarations

- From the workspace root, list diagram IDs with `python3 .agents/skills/ea-erd-to-ddl/scripts/inspect_ea.py FILE.qea`. For each diagram in scope, run `python3 .agents/skills/ea-functional-dependency-review/scripts/read_dependencies.py FILE.qea --diagram ID`. Both readers also accept QEAX files.
- Review visible UML Dependency connectors in the selected diagram. Follow the arrow direction even when it reverses the stored connector endpoints. A direct attribute-to-attribute arrow declares a dependency with one determinant attribute. The reader lists these in `dependencies`.
- For a composite determinant, connect two or more distinct ER attributes by directed arrows into the same EA Text element. Add one or more directed arrows from the Text element to the dependent ER attributes. Each outgoing arrow declares its own dependency from the full determinant set. For example, inputs A, B, C and outputs D, E declare `{A, B, C} → D` and `{A, B, C} → E`. The Text element groups the determinant regardless of its displayed text. The reader lists these rules in `compositeDependencies` with the shared incoming connector references and the rule's outgoing connector reference. Report incomplete or ambiguous arrow groups.
- Use the diagram inspector and follow `ERD_Connector` links to establish the owner of each attribute, including any composite-attribute path. Use element IDs to distinguish repeated names.

## Check and report

- Report each distinct dependency as determinant → dependent with its owning entity or relationship and the connector references. Group duplicate declarations by the unordered set of determinant attribute IDs and the dependent attribute ID. Report all their connector references. Treat A → B and B → A as distinct declarations.
- Flag dependencies with endpoints in different owners or with uncertain relation scope. Ask which relation the dependency applies to. Multiple direct arrows to one dependent declare separate rules. Use all determinant attributes together when computing closures for a composite dependency.
- Distinguish declared dependencies from dependencies implied by those declarations. A model review establishes what the diagram declares and where it is ambiguous. It does not establish whether data satisfies the dependency. Check supplied data only when requested and the relation and its columns are known.
- Keep the review read-only. Deliver the findings without modifying the model or generating SQL schema files.

## Check entity tables for BCNF

1. For each entity in scope, identify the business attributes of the relation that the model would produce. If an ER mapping combines or splits attributes across tables, state which attribute set each verdict covers. Exclude generated technical IDs. Retain attributes marked as the model's primary key as ordinary attributes, and ignore all key markings for this check.
2. Build the dependency set exclusively from explicit, unambiguous functional dependencies applicable to the relation and their logical consequences. Primary keys, foreign keys, and uniqueness declarations supply no additional dependencies for this check. Flag uncertain relation scope or conditional rules that affect the result. For a projected relation, compute closures under the original dependencies and restrict them to the projected attributes, so implied dependencies survive projection.
3. Derive candidate keys. Starting from each candidate attribute set, repeatedly add the right-hand attributes of every dependency whose left-hand attributes are already present. Consider attribute sets in increasing size, including the empty set. A set is a candidate key if its closure covers the relation and it contains no smaller candidate key. Skip supersets of already established candidate keys when searching for minimal keys.
4. For each nontrivial dependency X → Y in a generating set for the relation, verify that the closure of X covers every attribute in that relation. If testing a projection without a projected generating set, test every subset X of the projected attributes. Any X whose closure adds projected attributes but fails to cover the relation witnesses a BCNF violation.
5. Report the relation, its derived candidate keys, and a verdict with respect to the modeled dependencies. For a violation, give the dependency, the closure of its determinant within the relation, and the missing attributes. When evidence is incomplete, label the verdict accordingly. No declared dependencies means there is no demonstrated violation and only the full attribute set follows as a candidate key under the empty dependency set.

## Check the primary key declared in the diagram

1. Run this test separately from the BCNF check. First derive the candidate keys for each entity from its applicable functional dependencies using the closure and minimality procedure above. Ignore key markings during that derivation.
2. Read the entity's declared primary key from the diagram, including its `attributeType = primaryKey` tags. Treat all parts of a composite key as one unordered set. Match attributes by model identity and use the same relation scope for the declared key and the derived keys. For a weak entity, include the identifying owner only when the diagram establishes it as part of the full identifier and it is represented in the reviewed relation. Flag an unresolved partial key.
3. Report **Pass** when the declared key exactly matches one of the derived candidate keys. Other derived candidate keys may coexist. Otherwise report **Fail** to the user and explain the reason. If the declared key's closure misses attributes, list them. If it determines the relation but is not minimal, show a smaller derived key it contains. If a missing or ambiguous declaration or dependency prevents the comparison, report that the test could not establish a match and identify the missing evidence.
4. Show the declared key, the derived candidate keys, and the result for each entity. Keep this result independent of the table's BCNF verdict.

## Suggest improvements after failed checks

- **BCNF violation.** If the violating dependency X → Y reflects a confirmed business rule, propose a lossless decomposition and name the attributes and candidate keys of the resulting relations. Use X ∪ Y and R − (Y − X) as a split of R on the violation. Recheck the results using the projected dependencies and say whether the original dependencies remain enforceable within the individual relations. Identify any dependency that would require checking across relations.
- **Primary key mismatch.** If the declared key is too large, show which attributes can be removed to obtain a derived candidate key. If it does not determine the relation, propose a derived candidate key and explain which attributes the declared key cannot determine. If the declared key reflects the intended business identifier, ask which missing dependency is a real business rule before suggesting that it be modeled.
- **Missing or ambiguous evidence.** Ask a focused question about the affected determinant, dependent, arrow direction, relation scope, or key declaration. Tie each proposal to the specific failed check and the affected model elements. Present changes for review and keep the model read-only.
