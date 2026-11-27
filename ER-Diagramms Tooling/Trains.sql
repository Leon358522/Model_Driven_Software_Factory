-- Source: specs/THRO_Students_and_Lecturers.qea, Trains diagram (ID 2).
-- Run in the current database for the Trains package.
-- The model's minimum of one Carriage per Train and one Seat per Carriage
-- is not enforced by the foreign keys. Each Carriage and Seat has one owner.
-- Physical choices: dbo, INT identity keys, and Unicode text.
-- Assumed lengths: Feature.Label NVARCHAR(256) for its unique key and
-- Seat.is_Window BINARY(1) for the modeled binary attribute.
-- Foreign keys use SQL Server's default NO ACTION for updates and deletes.

CREATE TABLE [dbo].[Train] (
    [TrainID] INT IDENTITY(1, 1) NOT NULL,
    [Train_No] INT NOT NULL,
    [Operator] NVARCHAR(MAX) NOT NULL,
    CONSTRAINT [PK_Train] PRIMARY KEY ([TrainID]),
    CONSTRAINT [UQ_Train_Train_No] UNIQUE ([Train_No])
);

CREATE TABLE [dbo].[Carriage] (
    [CarriageID] INT IDENTITY(1, 1) NOT NULL,
    [No] INT NOT NULL,
    [Manufacturing_Date] DATE NOT NULL,
    [TrainID] INT NOT NULL,
    CONSTRAINT [PK_Carriage] PRIMARY KEY ([CarriageID]),
    CONSTRAINT [UQ_Carriage_No] UNIQUE ([No]),
    CONSTRAINT [FK_Carriage_Train] FOREIGN KEY ([TrainID])
        REFERENCES [dbo].[Train] ([TrainID])
);

CREATE TABLE [dbo].[Seat] (
    [SeatID] INT IDENTITY(1, 1) NOT NULL,
    [Seat_No] INT NOT NULL,
    [is_Window] BINARY(1) NOT NULL,
    [CarriageID] INT NOT NULL,
    CONSTRAINT [PK_Seat] PRIMARY KEY ([SeatID]),
    CONSTRAINT [UQ_Seat_CarriageID_Seat_No] UNIQUE ([CarriageID], [Seat_No]),
    CONSTRAINT [FK_Seat_Carriage_is_in] FOREIGN KEY ([CarriageID])
        REFERENCES [dbo].[Carriage] ([CarriageID])
);

CREATE TABLE [dbo].[Feature] (
    [FeatureID] INT IDENTITY(1, 1) NOT NULL,
    [Label] NVARCHAR(256) NOT NULL,
    CONSTRAINT [PK_Feature] PRIMARY KEY ([FeatureID]),
    CONSTRAINT [UQ_Feature_Label] UNIQUE ([Label])
);

-- The modeled Carriage-to-Feature relationship is named "has".
CREATE TABLE [dbo].[Carriage_has_Feature] (
    [CarriageID] INT NOT NULL,
    [FeatureID] INT NOT NULL,
    CONSTRAINT [PK_Carriage_has_Feature] PRIMARY KEY ([CarriageID], [FeatureID]),
    CONSTRAINT [FK_Carriage_has_Feature_Carriage] FOREIGN KEY ([CarriageID])
        REFERENCES [dbo].[Carriage] ([CarriageID]),
    CONSTRAINT [FK_Carriage_has_Feature_Feature] FOREIGN KEY ([FeatureID])
        REFERENCES [dbo].[Feature] ([FeatureID])
);
