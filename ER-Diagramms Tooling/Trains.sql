/*
  Source: specs/THRO_Students_and_Lecturers.qea, diagram "Trains"
  Intended database: Trains
  Dialect: Microsoft SQL Server

  This script contains the mappings that can be derived without resolving the
  conflicting weak-entity marks. Seat and Feature mappings are intentionally
  omitted pending clarification described below.

  Open modeling issues:
  - Seat has isWeakEntity=true, but `is_in` isWeak is false. The weak entity's
    identifying owner and identifying relationship are therefore not
    established; the DDL for Seat and `is_in` is withheld.
  - `has` (Carriage–Feature) isWeak=true, but Feature has isWeakEntity=false.
    Whether this is identifying or an ordinary M:N relationship is unclear;
    its association DDL is withheld.
  - Ordinary attribute requiredness is unspecified; non-key attributes are
    nullable. Text sizes are absent; Operator uses nvarchar(max).
  - The 1..* / 1 cardinalities on `consots_of` map each Carriage to exactly
    one Train and each Train to one or more Carriages. The FK enforces the
    former, but SQL Server does not enforce the latter by this FK alone.
*/

CREATE SCHEMA [Trains];
GO

CREATE TABLE [Trains].[Train] (
    [Train_ID] bigint IDENTITY(1,1) NOT NULL,
    [Train_No] int NOT NULL,
    [Operator] nvarchar(max) NULL,
    CONSTRAINT [PK_Train] PRIMARY KEY ([Train_ID]),
    CONSTRAINT [UQ_Train_Train_No] UNIQUE ([Train_No])
);
GO

CREATE TABLE [Trains].[Carriage] (
    [Carriage_ID] bigint IDENTITY(1,1) NOT NULL,
    [No] int NOT NULL,
    [Manufacturing_Date] date NULL,
    [Train_ID] bigint NOT NULL,
    CONSTRAINT [PK_Carriage] PRIMARY KEY ([Carriage_ID]),
    CONSTRAINT [UQ_Carriage_No] UNIQUE ([No]),
    CONSTRAINT [FK_Carriage_Train] FOREIGN KEY ([Train_ID])
        REFERENCES [Trains].[Train] ([Train_ID])
);
GO

/* Functional dependency and key review, diagram scope only:
   Train: Train_No -> Operator (connector 52). Candidate key {Train_No}; BCNF
   passes. The marked key {Train_No} matches.
   Carriage: No -> Manufacturing_Date (connector 54). Candidate key {No}; BCNF
   passes. The marked key {No} matches.
   Seat: the composite rule {Carriage.No, Seat_No} -> is_Window (connectors
   55-57) crosses attribute owners. No relation scope is declared, and the
   weak-entity identifying owner is unresolved. BCNF, a full candidate key,
   and the marked partial key cannot be established.
   Feature: no functional dependencies are declared. With the empty FD set,
   the only derived candidate key is the full attribute set {Label}; that
   happens to equal the marked key, but no independence from other attributes
   can be assessed. No BCNF violation is demonstrated.
   No FD review is possible for the unresolved relationship mappings. */
