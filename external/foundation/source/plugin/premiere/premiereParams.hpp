#pragma once

#include <PrSDKExport.h>
#include <PrSDKMALErrors.h>
#include <PrSDKExportParamSuite.h>

prMALError generateDefaultParams(exportStdParms *stdParms, exGenerateDefaultParamRec *generateDefaultParamRec);
prMALError postProcessParams(exportStdParms *stdParmsP, exPostProcessParamsRec *postProcessParamsRecP);
prMALError getParamSummary(exportStdParms *stdParmsP, exParamSummaryRec *summaryRecP);
prMALError paramButton(exportStdParms *stdParmsP, exParamButtonRec *getFilePrefsRecP);
float getNoiseSetting(PrSDKExportParamSuite* suite, csSDK_uint32 exID);   // 1.3.0, percent, 0 = off
void getGpuSettings(PrSDKExportParamSuite* suite, csSDK_uint32 exID, bool& gpuOn, bool& hapRBest);   // 1.7.0
prMALError validateParamChanged(exportStdParms *stdParmsP, exParamChangedRec *validateParamChangedRecP);
