/*
  Source: specs/THRO_Students_and_Lecturers.qea, diagram "Logical"
  Intended database: THRO_Students_and_Lectures
  Dialect: Microsoft SQL Server

  Mapping notes:
  - The ERD defines no nullability for ordinary attributes. They are nullable;
    modeled business keys are NOT NULL.
  - Text sizes are absent. Bounded nvarchar columns below are used only where
    SQL Server requires indexable columns; other text uses nvarchar(max).
  - `visits` and `provides` are n-ary association nodes, but the diagram has no
    endpoint cardinality declarations for them. This draft requires the endpoint
    FKs for recorded associations and uses generated IDs as required for n-ary
    relationships. It does not assert uniqueness or minimum participation.
  - The minimum participation implied by any relationship cannot be fully
    enforced by these foreign keys.
*/

CREATE SCHEMA [THRO_Students_and_Lectures];
GO

CREATE TABLE [THRO_Students_and_Lectures].[Student] (
    [Student_ID] bigint IDENTITY(1,1) NOT NULL,
    [MatNr] int NOT NULL,
    [Tel] nvarchar(max) NULL,
    [Name] nvarchar(max) NULL,
    CONSTRAINT [PK_Student] PRIMARY KEY ([Student_ID]),
    CONSTRAINT [UQ_Student_MatNr] UNIQUE ([MatNr])
);
GO

CREATE TABLE [THRO_Students_and_Lectures].[Lecturer] (
    [Lecturer_ID] bigint IDENTITY(1,1) NOT NULL,
    [Login_name] nvarchar(450) NOT NULL,
    [Office] nvarchar(max) NULL,
    [Name] nvarchar(max) NULL,
    CONSTRAINT [PK_Lecturer] PRIMARY KEY ([Lecturer_ID]),
    CONSTRAINT [UQ_Lecturer_Login_name] UNIQUE ([Login_name])
);
GO

CREATE TABLE [THRO_Students_and_Lectures].[Lecture] (
    [Lecture_ID] bigint IDENTITY(1,1) NOT NULL,
    [Name] nvarchar(400) NOT NULL,
    [Semester] nvarchar(400) NOT NULL,
    [Room] nvarchar(max) NULL,
    CONSTRAINT [PK_Lecture] PRIMARY KEY ([Lecture_ID]),
    CONSTRAINT [UQ_Lecture_Name_Semester] UNIQUE ([Name], [Semester])
);
GO

CREATE TABLE [THRO_Students_and_Lectures].[Visits] (
    [Visits_ID] bigint IDENTITY(1,1) NOT NULL,
    [Student_ID] bigint NOT NULL,
    [Lecture_ID] bigint NOT NULL,
    [Grade] decimal(18,4) NULL,
    CONSTRAINT [PK_Visits] PRIMARY KEY ([Visits_ID]),
    CONSTRAINT [FK_Visits_Student] FOREIGN KEY ([Student_ID])
        REFERENCES [THRO_Students_and_Lectures].[Student] ([Student_ID]),
    CONSTRAINT [FK_Visits_Lecture] FOREIGN KEY ([Lecture_ID])
        REFERENCES [THRO_Students_and_Lectures].[Lecture] ([Lecture_ID])
);
GO

CREATE TABLE [THRO_Students_and_Lectures].[Provides] (
    [Provides_ID] bigint IDENTITY(1,1) NOT NULL,
    [Lecturer_ID] bigint NOT NULL,
    [Lecture_ID] bigint NOT NULL,
    CONSTRAINT [PK_Provides] PRIMARY KEY ([Provides_ID]),
    CONSTRAINT [FK_Provides_Lecturer] FOREIGN KEY ([Lecturer_ID])
        REFERENCES [THRO_Students_and_Lectures].[Lecturer] ([Lecturer_ID]),
    CONSTRAINT [FK_Provides_Lecture] FOREIGN KEY ([Lecture_ID])
        REFERENCES [THRO_Students_and_Lectures].[Lecture] ([Lecture_ID])
);
GO

/* Functional dependency and key review, diagram scope only:
   Student: MatNr -> Tel (connectors 40 and 41, duplicate declaration) and
   MatNr -> Name (42). Candidate key {MatNr}; BCNF passes. The marked key
   {MatNr} matches.
   Lecturer: Login_name -> Office (43), Name (44). Candidate key {Login_name};
   BCNF passes. The marked key {Login_name} matches.
   Lecture: {Name, Semester} -> Room (45-47). Candidate key {Name, Semester};
   BCNF passes. The marked composite key matches.
   visits: {MatNr, Lecture.Name, Lecture.Semester} -> Grade (48-51). On the
   modeled visit attributes this determinant covers the relation, so the
   candidate key is {MatNr, Lecture.Name, Lecture.Semester}; BCNF passes.
   Whether this uniqueness rule is intended for repeated visits is not stated.
   provides: no declared functional dependencies; with the empty FD set only
   the full modeled attribute set is a candidate key. No BCNF violation is
   demonstrated. The model supplies no determinant for this association.
   Candidate-key derivation here ignores declared key markings and generated
   technical IDs, as required by the review method. */
