List of allowed fields for Novsys Worklist SCP
======================

[R] = returning key only
[M] = allow match by this field, also returning key

    (0008,0005) [R] SpecificCharacterSet  
    (0008,0050) [M] AccessionNumber  
    (0008,0080) [R] InstitutionName  
    (0008,0081) [R] InstitutionAddress  
    (0008,0090) [M] ReferringPhysicianName  
    (0008,1040) [M] InstitutionalDepartmentName  
    (0008,1080) [R] AdmittingDiagnosesDescription  
    (0008,1110) [R] ReferencedStudySequence {  
        (0008,1150) [R] ReferencedSOPClassUID  
        (0008,1155) [R] ReferencedSOPInstanceUID  
    }  
    (0008,1120) [R] ReferencedPatientSequence {  
        (0008,1150) [R] ReferencedSOPClassUID  
        (0008,1155) [R] ReferencedSOPInstanceUID  
    }  
    (0010,0010) [M] PatientName  
    (0010,0020) [M] PatientID  
    (0010,0030) [R] PatientBirthDate  
    (0010,0030) [M] PatientBirthDate  
    (0010,0040) [M] PatientSex  
    (0010,1000) [R] OtherPatientIDs  
    (0010,1001) [R] OtherPatientNames  
    (0010,1020) [R] PatientSize  
    (0010,1030) [R] PatientWeight  
    (0010,1040) [R] PatientAddress  
    (0010,1080) [R] MilitaryRank  
    (0010,2000) [R] MedicalAlerts  
    (0010,2110) [R] Allergies  
    (0010,2160) [R] EthnicGroup  
    (0010,21a0) [R] SmokingStatus  
    (0010,21b0) [R] AdditionalPatientHistory  
    (0010,21c0) [R] PregnancyStatus  
    (0010,21d0) [R] LastMenstrualDate  
    (0010,4000) [R] PatientComments  
    (0020,000d) [R] StudyInstanceUID  
    (0032,1032) [M] RequestingPhysician  
    (0032,1033) [R] RequestingService  
    (0032,1060) [R] RequestedProcedureDescription  
    (0032,1064) [R] RequestedProcedureCodeSequence {  
        (0008,0100) [R] CodeValue  
        (0008,0102) [R] CodingSchemeDesignator  
        (0008,0103) [R] CodingSchemeVersion  
        (0008,0104) [R] CodeMeaning  
    }  
    (0038,0010) [M] AdmissionID  
    (0038,0011) [R] RETIRED_IssuerOfAdmissionID  
    (0038,0050) [R] SpecialNeeds  
    (0038,0300) [R] CurrentPatientLocation  
    (0038,0500) [R] PatientState  
    (0040,0100) [M] ScheduledProcedureStepSequence {  
        (0008,0060) [M] Modality  
        (0032,1070) [R] RequestedContrastAgent  
        (0040,0001) [M] ScheduledStationAETitle  
        (0040,0002) [M] ScheduledProcedureStepStartDate  
        (0040,0003) [M] ScheduledProcedureStepStartTime  
        (0040,0004) [R] ScheduledProcedureStepEndDate  
        (0040,0005) [R] ScheduledProcedureStepEndTime  
        (0040,0006) [M] ScheduledPerformingPhysicianName  
        (0040,0007) [R] ScheduledProcedureStepDescription  
        (0040,0008) [R] ScheduledProtocolCodeSequence {  
            (0008,0100) [R] CodeValue  
            (0008,0102) [R] CodingSchemeDesignator  
            (0008,0103) [R] CodingSchemeVersion  
            (0008,0104) [R] CodeMeaning  
        }  
        (0040,0009) [R] ScheduledProcedureStepID  
        (0040,0010) [R] ScheduledStationName  
        (0040,0011) [R] ScheduledProcedureStepLocation  
        (0040,0012) [R] PreMedication  
        (0040,0020) [R] ScheduledProcedureStepStatus  
        (0040,0400) [R] CommentsOnTheScheduledProcedureStep  
    }  
    (0040,1001) [M] RequestedProcedureID  
    (0040,1002) [R] ReasonForTheRequestedProcedure  
    (0040,1003) [M] RequestedProcedurePriority  
    (0040,1004) [R] PatientTransportArrangements  
    (0040,1005) [R] RequestedProcedureLocation  
    (0040,1008) [R] ConfidentialityCode  
    (0040,1009) [R] ReportingPriority  
    (0040,1010) [R] NamesOfIntendedRecipientsOfResults  
    (0040,1400) [R] RequestedProcedureComments  
    (0040,2001) [R] RETIRED_ReasonForTheImagingServiceRequest  
    (0040,2004) [R] IssueDateOfImagingServiceRequest  
    (0040,2005) [R] IssueTimeOfImagingServiceRequest  
    (0040,2008) [R] OrderEnteredBy  
    (0040,2009) [R] OrderEntererLocation  
    (0040,2010) [R] OrderCallbackPhoneNumber  
    (0040,2016) [R] PlacerOrderNumberImagingServiceRequest  
    (0040,2017) [R] FillerOrderNumberImagingServiceRequest  
    (0040,2400) [R] ImagingServiceRequestComments  
    (0040,3001) [R] ConfidentialityConstraintOnPatientDataDescription  
