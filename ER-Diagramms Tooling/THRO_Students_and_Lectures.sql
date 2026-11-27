-- Source: specs/THRO_Students_and_Lecturers.qea, Logical diagram (ID 1).
-- Chen participation: each Lecture has zero or one Lecturer; each Lecturer
-- can provide zero or more Lectures. Student and Lecture can each have zero
-- or more Visits_lecture links.
-- Physical choices: dbo schema, INT generated IDs, and Unicode text.
-- Assumed key types and lengths: Login_name NVARCHAR(128),
-- Lecture.Name NVARCHAR(256), and Lecture.Semester NVARCHAR(64).
-- Assumed grade precision: DECIMAL(18, 4). No grade range is modeled.
-- Foreign keys use SQL Server's default NO ACTION for updates and deletes.

CREATE TABLE [dbo].[Student] (
    [StudentID] INT IDENTITY(1, 1) NOT NULL,
    [MatNr] INT NOT NULL,
    [Tel] NVARCHAR(MAX) NULL,
    [Name] NVARCHAR(MAX) NOT NULL,
    CONSTRAINT [PK_Student] PRIMARY KEY ([StudentID]),
    CONSTRAINT [UQ_Student_MatNr] UNIQUE ([MatNr])
);

CREATE TABLE [dbo].[Lecturer] (
    [LecturerID] INT IDENTITY(1, 1) NOT NULL,
    [Login_name] NVARCHAR(128) NOT NULL,
    [Office] NVARCHAR(MAX) NULL,
    [Name] NVARCHAR(MAX) NOT NULL,
    CONSTRAINT [PK_Lecturer] PRIMARY KEY ([LecturerID]),
    CONSTRAINT [UQ_Lecturer_Login_name] UNIQUE ([Login_name])
);

CREATE TABLE [dbo].[Lecture] (
    [LectureID] INT IDENTITY(1, 1) NOT NULL,
    [Name] NVARCHAR(256) NOT NULL,
    [Semester] NVARCHAR(64) NOT NULL,
    [Room] NVARCHAR(MAX) NULL,
    [LecturerID] INT NULL,
    CONSTRAINT [PK_Lecture] PRIMARY KEY ([LectureID]),
    CONSTRAINT [UQ_Lecture_Name_Semester] UNIQUE ([Name], [Semester]),
    CONSTRAINT [FK_Lecture_Provides_lecture] FOREIGN KEY ([LecturerID])
        REFERENCES [dbo].[Lecturer] ([LecturerID])
);

CREATE TABLE [dbo].[Visits_lecture] (
    [StudentID] INT NOT NULL,
    [LectureID] INT NOT NULL,
    [Grade] DECIMAL(18, 4) NULL,
    CONSTRAINT [PK_Visits_lecture] PRIMARY KEY ([StudentID], [LectureID]),
    CONSTRAINT [FK_Visits_lecture_Student] FOREIGN KEY ([StudentID])
        REFERENCES [dbo].[Student] ([StudentID]),
    CONSTRAINT [FK_Visits_lecture_Lecture] FOREIGN KEY ([LectureID])
        REFERENCES [dbo].[Lecture] ([LectureID])
);
