; Generated System32 mfplat.dll x64 MASM lazy-init jump-table proxy stubs
EXTERN g_mfplat_procs:QWORD
EXTERN mfplat_resolve_slot:PROC

.code
mfplat_lazy_dispatch PROC FRAME
    sub rsp, 88h
    .allocstack 88h
    .endprolog
    mov qword ptr [rsp + 20h], rcx
    mov qword ptr [rsp + 28h], rdx
    mov qword ptr [rsp + 30h], r8
    mov qword ptr [rsp + 38h], r9
    movdqa xmmword ptr [rsp + 40h], xmm0
    movdqa xmmword ptr [rsp + 50h], xmm1
    movdqa xmmword ptr [rsp + 60h], xmm2
    movdqa xmmword ptr [rsp + 70h], xmm3

    mov ecx, eax
    call mfplat_resolve_slot

    movdqa xmm3, xmmword ptr [rsp + 70h]
    movdqa xmm2, xmmword ptr [rsp + 60h]
    movdqa xmm1, xmmword ptr [rsp + 50h]
    movdqa xmm0, xmmword ptr [rsp + 40h]
    mov r9, qword ptr [rsp + 38h]
    mov r8, qword ptr [rsp + 30h]
    mov rdx, qword ptr [rsp + 28h]
    mov rcx, qword ptr [rsp + 20h]
    add rsp, 88h
    jmp rax
mfplat_lazy_dispatch ENDP

PUBLIC mfproxy_FormatTagFromWfx
mfproxy_FormatTagFromWfx PROC
    mov rax, qword ptr [g_mfplat_procs + 0]
    test rax, rax
    jz slow_0
    jmp rax
slow_0:
    mov eax, 0
    jmp mfplat_lazy_dispatch
mfproxy_FormatTagFromWfx ENDP
PUBLIC mfproxy_MFEnumLocalMFTRegistrations
mfproxy_MFEnumLocalMFTRegistrations PROC
    mov rax, qword ptr [g_mfplat_procs + 8]
    test rax, rax
    jz slow_1
    jmp rax
slow_1:
    mov eax, 1
    jmp mfplat_lazy_dispatch
mfproxy_MFEnumLocalMFTRegistrations ENDP
PUBLIC mfproxy_MFGetPlatformFlags
mfproxy_MFGetPlatformFlags PROC
    mov rax, qword ptr [g_mfplat_procs + 16]
    test rax, rax
    jz slow_2
    jmp rax
slow_2:
    mov eax, 2
    jmp mfplat_lazy_dispatch
mfproxy_MFGetPlatformFlags ENDP
PUBLIC mfproxy_MFGetPlatformVersion
mfproxy_MFGetPlatformVersion PROC
    mov rax, qword ptr [g_mfplat_procs + 24]
    test rax, rax
    jz slow_3
    jmp rax
slow_3:
    mov eax, 3
    jmp mfplat_lazy_dispatch
mfproxy_MFGetPlatformVersion ENDP
PUBLIC mfproxy_MFGetRandomNumber
mfproxy_MFGetRandomNumber PROC
    mov rax, qword ptr [g_mfplat_procs + 32]
    test rax, rax
    jz slow_4
    jmp rax
slow_4:
    mov eax, 4
    jmp mfplat_lazy_dispatch
mfproxy_MFGetRandomNumber ENDP
PUBLIC mfproxy_MFIsFeatureEnabled
mfproxy_MFIsFeatureEnabled PROC
    mov rax, qword ptr [g_mfplat_procs + 40]
    test rax, rax
    jz slow_5
    jmp rax
slow_5:
    mov eax, 5
    jmp mfplat_lazy_dispatch
mfproxy_MFIsFeatureEnabled ENDP
PUBLIC mfproxy_MFPlatformBigEndian
mfproxy_MFPlatformBigEndian PROC
    mov rax, qword ptr [g_mfplat_procs + 48]
    test rax, rax
    jz slow_6
    jmp rax
slow_6:
    mov eax, 6
    jmp mfplat_lazy_dispatch
mfproxy_MFPlatformBigEndian ENDP
PUBLIC mfproxy_MFPlatformLittleEndian
mfproxy_MFPlatformLittleEndian PROC
    mov rax, qword ptr [g_mfplat_procs + 56]
    test rax, rax
    jz slow_7
    jmp rax
slow_7:
    mov eax, 7
    jmp mfplat_lazy_dispatch
mfproxy_MFPlatformLittleEndian ENDP
PUBLIC mfproxy_ValidateWaveFormat
mfproxy_ValidateWaveFormat PROC
    mov rax, qword ptr [g_mfplat_procs + 64]
    test rax, rax
    jz slow_8
    jmp rax
slow_8:
    mov eax, 8
    jmp mfplat_lazy_dispatch
mfproxy_ValidateWaveFormat ENDP
PUBLIC mfproxy_CopyPropVariant
mfproxy_CopyPropVariant PROC
    mov rax, qword ptr [g_mfplat_procs + 72]
    test rax, rax
    jz slow_9
    jmp rax
slow_9:
    mov eax, 9
    jmp mfplat_lazy_dispatch
mfproxy_CopyPropVariant ENDP
PUBLIC mfproxy_CreatePropVariant
mfproxy_CreatePropVariant PROC
    mov rax, qword ptr [g_mfplat_procs + 80]
    test rax, rax
    jz slow_10
    jmp rax
slow_10:
    mov eax, 10
    jmp mfplat_lazy_dispatch
mfproxy_CreatePropVariant ENDP
PUBLIC mfproxy_CreatePropertyStore
mfproxy_CreatePropertyStore PROC
    mov rax, qword ptr [g_mfplat_procs + 88]
    test rax, rax
    jz slow_11
    jmp rax
slow_11:
    mov eax, 11
    jmp mfplat_lazy_dispatch
mfproxy_CreatePropertyStore ENDP
PUBLIC mfproxy_DestroyPropVariant
mfproxy_DestroyPropVariant PROC
    mov rax, qword ptr [g_mfplat_procs + 96]
    test rax, rax
    jz slow_12
    jmp rax
slow_12:
    mov eax, 12
    jmp mfplat_lazy_dispatch
mfproxy_DestroyPropVariant ENDP
PUBLIC mfproxy_GetAMSubtypeFromD3DFormat
mfproxy_GetAMSubtypeFromD3DFormat PROC
    mov rax, qword ptr [g_mfplat_procs + 104]
    test rax, rax
    jz slow_13
    jmp rax
slow_13:
    mov eax, 13
    jmp mfplat_lazy_dispatch
mfproxy_GetAMSubtypeFromD3DFormat ENDP
PUBLIC mfproxy_GetD3DFormatFromMFSubtype
mfproxy_GetD3DFormatFromMFSubtype PROC
    mov rax, qword ptr [g_mfplat_procs + 112]
    test rax, rax
    jz slow_14
    jmp rax
slow_14:
    mov eax, 14
    jmp mfplat_lazy_dispatch
mfproxy_GetD3DFormatFromMFSubtype ENDP
PUBLIC mfproxy_MFAddPeriodicCallback
mfproxy_MFAddPeriodicCallback PROC
    mov rax, qword ptr [g_mfplat_procs + 120]
    test rax, rax
    jz slow_15
    jmp rax
slow_15:
    mov eax, 15
    jmp mfplat_lazy_dispatch
mfproxy_MFAddPeriodicCallback ENDP
PUBLIC mfproxy_MFAllocateSerialWorkQueue
mfproxy_MFAllocateSerialWorkQueue PROC
    mov rax, qword ptr [g_mfplat_procs + 128]
    test rax, rax
    jz slow_16
    jmp rax
slow_16:
    mov eax, 16
    jmp mfplat_lazy_dispatch
mfproxy_MFAllocateSerialWorkQueue ENDP
PUBLIC mfproxy_MFAllocateWorkQueue
mfproxy_MFAllocateWorkQueue PROC
    mov rax, qword ptr [g_mfplat_procs + 136]
    test rax, rax
    jz slow_17
    jmp rax
slow_17:
    mov eax, 17
    jmp mfplat_lazy_dispatch
mfproxy_MFAllocateWorkQueue ENDP
PUBLIC mfproxy_MFAllocateWorkQueueEx
mfproxy_MFAllocateWorkQueueEx PROC
    mov rax, qword ptr [g_mfplat_procs + 144]
    test rax, rax
    jz slow_18
    jmp rax
slow_18:
    mov eax, 18
    jmp mfplat_lazy_dispatch
mfproxy_MFAllocateWorkQueueEx ENDP
PUBLIC mfproxy_MFAppendCollection
mfproxy_MFAppendCollection PROC
    mov rax, qword ptr [g_mfplat_procs + 152]
    test rax, rax
    jz slow_19
    jmp rax
slow_19:
    mov eax, 19
    jmp mfplat_lazy_dispatch
mfproxy_MFAppendCollection ENDP
PUBLIC mfproxy_MFAverageTimePerFrameToFrameRate
mfproxy_MFAverageTimePerFrameToFrameRate PROC
    mov rax, qword ptr [g_mfplat_procs + 160]
    test rax, rax
    jz slow_20
    jmp rax
slow_20:
    mov eax, 20
    jmp mfplat_lazy_dispatch
mfproxy_MFAverageTimePerFrameToFrameRate ENDP
PUBLIC mfproxy_MFBeginCreateFile
mfproxy_MFBeginCreateFile PROC
    mov rax, qword ptr [g_mfplat_procs + 168]
    test rax, rax
    jz slow_21
    jmp rax
slow_21:
    mov eax, 21
    jmp mfplat_lazy_dispatch
mfproxy_MFBeginCreateFile ENDP
PUBLIC mfproxy_MFBeginGetHostByName
mfproxy_MFBeginGetHostByName PROC
    mov rax, qword ptr [g_mfplat_procs + 176]
    test rax, rax
    jz slow_22
    jmp rax
slow_22:
    mov eax, 22
    jmp mfplat_lazy_dispatch
mfproxy_MFBeginGetHostByName ENDP
PUBLIC mfproxy_MFBeginRegisterWorkQueueWithMMCSS
mfproxy_MFBeginRegisterWorkQueueWithMMCSS PROC
    mov rax, qword ptr [g_mfplat_procs + 184]
    test rax, rax
    jz slow_23
    jmp rax
slow_23:
    mov eax, 23
    jmp mfplat_lazy_dispatch
mfproxy_MFBeginRegisterWorkQueueWithMMCSS ENDP
PUBLIC mfproxy_MFBeginRegisterWorkQueueWithMMCSSEx
mfproxy_MFBeginRegisterWorkQueueWithMMCSSEx PROC
    mov rax, qword ptr [g_mfplat_procs + 192]
    test rax, rax
    jz slow_24
    jmp rax
slow_24:
    mov eax, 24
    jmp mfplat_lazy_dispatch
mfproxy_MFBeginRegisterWorkQueueWithMMCSSEx ENDP
PUBLIC mfproxy_MFBeginUnregisterWorkQueueWithMMCSS
mfproxy_MFBeginUnregisterWorkQueueWithMMCSS PROC
    mov rax, qword ptr [g_mfplat_procs + 200]
    test rax, rax
    jz slow_25
    jmp rax
slow_25:
    mov eax, 25
    jmp mfplat_lazy_dispatch
mfproxy_MFBeginUnregisterWorkQueueWithMMCSS ENDP
PUBLIC mfproxy_MFCalculateBitmapImageSize
mfproxy_MFCalculateBitmapImageSize PROC
    mov rax, qword ptr [g_mfplat_procs + 208]
    test rax, rax
    jz slow_26
    jmp rax
slow_26:
    mov eax, 26
    jmp mfplat_lazy_dispatch
mfproxy_MFCalculateBitmapImageSize ENDP
PUBLIC mfproxy_MFCalculateImageSize
mfproxy_MFCalculateImageSize PROC
    mov rax, qword ptr [g_mfplat_procs + 216]
    test rax, rax
    jz slow_27
    jmp rax
slow_27:
    mov eax, 27
    jmp mfplat_lazy_dispatch
mfproxy_MFCalculateImageSize ENDP
PUBLIC mfproxy_MFCallStackTracingClearSnapshot
mfproxy_MFCallStackTracingClearSnapshot PROC
    mov rax, qword ptr [g_mfplat_procs + 224]
    test rax, rax
    jz slow_28
    jmp rax
slow_28:
    mov eax, 28
    jmp mfplat_lazy_dispatch
mfproxy_MFCallStackTracingClearSnapshot ENDP
PUBLIC mfproxy_MFCallStackTracingLogSessionErrors
mfproxy_MFCallStackTracingLogSessionErrors PROC
    mov rax, qword ptr [g_mfplat_procs + 232]
    test rax, rax
    jz slow_29
    jmp rax
slow_29:
    mov eax, 29
    jmp mfplat_lazy_dispatch
mfproxy_MFCallStackTracingLogSessionErrors ENDP
PUBLIC mfproxy_MFCallStackTracingRestoreSnapshot
mfproxy_MFCallStackTracingRestoreSnapshot PROC
    mov rax, qword ptr [g_mfplat_procs + 240]
    test rax, rax
    jz slow_30
    jmp rax
slow_30:
    mov eax, 30
    jmp mfplat_lazy_dispatch
mfproxy_MFCallStackTracingRestoreSnapshot ENDP
PUBLIC mfproxy_MFCallStackTracingTakeSnapshot
mfproxy_MFCallStackTracingTakeSnapshot PROC
    mov rax, qword ptr [g_mfplat_procs + 248]
    test rax, rax
    jz slow_31
    jmp rax
slow_31:
    mov eax, 31
    jmp mfplat_lazy_dispatch
mfproxy_MFCallStackTracingTakeSnapshot ENDP
PUBLIC mfproxy_MFCanEnableHWDRMByDefault
mfproxy_MFCanEnableHWDRMByDefault PROC
    mov rax, qword ptr [g_mfplat_procs + 256]
    test rax, rax
    jz slow_32
    jmp rax
slow_32:
    mov eax, 32
    jmp mfplat_lazy_dispatch
mfproxy_MFCanEnableHWDRMByDefault ENDP
PUBLIC mfproxy_MFCancelCreateFile
mfproxy_MFCancelCreateFile PROC
    mov rax, qword ptr [g_mfplat_procs + 264]
    test rax, rax
    jz slow_33
    jmp rax
slow_33:
    mov eax, 33
    jmp mfplat_lazy_dispatch
mfproxy_MFCancelCreateFile ENDP
PUBLIC mfproxy_MFCancelWorkItem
mfproxy_MFCancelWorkItem PROC
    mov rax, qword ptr [g_mfplat_procs + 272]
    test rax, rax
    jz slow_34
    jmp rax
slow_34:
    mov eax, 34
    jmp mfplat_lazy_dispatch
mfproxy_MFCancelWorkItem ENDP
PUBLIC mfproxy_MFCheckEnabledViaAppService
mfproxy_MFCheckEnabledViaAppService PROC
    mov rax, qword ptr [g_mfplat_procs + 280]
    test rax, rax
    jz slow_35
    jmp rax
slow_35:
    mov eax, 35
    jmp mfplat_lazy_dispatch
mfproxy_MFCheckEnabledViaAppService ENDP
PUBLIC mfproxy_MFClearLocalMFTs
mfproxy_MFClearLocalMFTs PROC
    mov rax, qword ptr [g_mfplat_procs + 288]
    test rax, rax
    jz slow_36
    jmp rax
slow_36:
    mov eax, 36
    jmp mfplat_lazy_dispatch
mfproxy_MFClearLocalMFTs ENDP
PUBLIC mfproxy_MFCombineSamples
mfproxy_MFCombineSamples PROC
    mov rax, qword ptr [g_mfplat_procs + 296]
    test rax, rax
    jz slow_37
    jmp rax
slow_37:
    mov eax, 37
    jmp mfplat_lazy_dispatch
mfproxy_MFCombineSamples ENDP
PUBLIC mfproxy_MFCompareFullToPartialMediaType
mfproxy_MFCompareFullToPartialMediaType PROC
    mov rax, qword ptr [g_mfplat_procs + 304]
    test rax, rax
    jz slow_38
    jmp rax
slow_38:
    mov eax, 38
    jmp mfplat_lazy_dispatch
mfproxy_MFCompareFullToPartialMediaType ENDP
PUBLIC mfproxy_MFCompareSockaddrAddresses
mfproxy_MFCompareSockaddrAddresses PROC
    mov rax, qword ptr [g_mfplat_procs + 312]
    test rax, rax
    jz slow_39
    jmp rax
slow_39:
    mov eax, 39
    jmp mfplat_lazy_dispatch
mfproxy_MFCompareSockaddrAddresses ENDP
PUBLIC mfproxy_MFConvertColorInfoFromDXVA
mfproxy_MFConvertColorInfoFromDXVA PROC
    mov rax, qword ptr [g_mfplat_procs + 320]
    test rax, rax
    jz slow_40
    jmp rax
slow_40:
    mov eax, 40
    jmp mfplat_lazy_dispatch
mfproxy_MFConvertColorInfoFromDXVA ENDP
PUBLIC mfproxy_MFConvertColorInfoToDXVA
mfproxy_MFConvertColorInfoToDXVA PROC
    mov rax, qword ptr [g_mfplat_procs + 328]
    test rax, rax
    jz slow_41
    jmp rax
slow_41:
    mov eax, 41
    jmp mfplat_lazy_dispatch
mfproxy_MFConvertColorInfoToDXVA ENDP
PUBLIC mfproxy_MFConvertFromFP16Array
mfproxy_MFConvertFromFP16Array PROC
    mov rax, qword ptr [g_mfplat_procs + 336]
    test rax, rax
    jz slow_42
    jmp rax
slow_42:
    mov eax, 42
    jmp mfplat_lazy_dispatch
mfproxy_MFConvertFromFP16Array ENDP
PUBLIC mfproxy_MFConvertToFP16Array
mfproxy_MFConvertToFP16Array PROC
    mov rax, qword ptr [g_mfplat_procs + 344]
    test rax, rax
    jz slow_43
    jmp rax
slow_43:
    mov eax, 43
    jmp mfplat_lazy_dispatch
mfproxy_MFConvertToFP16Array ENDP
PUBLIC mfproxy_MFCopyImage
mfproxy_MFCopyImage PROC
    mov rax, qword ptr [g_mfplat_procs + 352]
    test rax, rax
    jz slow_44
    jmp rax
slow_44:
    mov eax, 44
    jmp mfplat_lazy_dispatch
mfproxy_MFCopyImage ENDP
PUBLIC mfproxy_MFCreate2DMediaBuffer
mfproxy_MFCreate2DMediaBuffer PROC
    mov rax, qword ptr [g_mfplat_procs + 360]
    test rax, rax
    jz slow_45
    jmp rax
slow_45:
    mov eax, 45
    jmp mfplat_lazy_dispatch
mfproxy_MFCreate2DMediaBuffer ENDP
PUBLIC mfproxy_MFCreate2DMediaBufferOn1DMediaBuffer
mfproxy_MFCreate2DMediaBufferOn1DMediaBuffer PROC
    mov rax, qword ptr [g_mfplat_procs + 368]
    test rax, rax
    jz slow_46
    jmp rax
slow_46:
    mov eax, 46
    jmp mfplat_lazy_dispatch
mfproxy_MFCreate2DMediaBufferOn1DMediaBuffer ENDP
PUBLIC mfproxy_MFCreateAMMediaTypeFromMFMediaType
mfproxy_MFCreateAMMediaTypeFromMFMediaType PROC
    mov rax, qword ptr [g_mfplat_procs + 376]
    test rax, rax
    jz slow_47
    jmp rax
slow_47:
    mov eax, 47
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateAMMediaTypeFromMFMediaType ENDP
PUBLIC mfproxy_MFCreateAlignedMemoryBuffer
mfproxy_MFCreateAlignedMemoryBuffer PROC
    mov rax, qword ptr [g_mfplat_procs + 384]
    test rax, rax
    jz slow_48
    jmp rax
slow_48:
    mov eax, 48
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateAlignedMemoryBuffer ENDP
PUBLIC mfproxy_MFCreateAlignedSharedMemoryBuffer
mfproxy_MFCreateAlignedSharedMemoryBuffer PROC
    mov rax, qword ptr [g_mfplat_procs + 392]
    test rax, rax
    jz slow_49
    jmp rax
slow_49:
    mov eax, 49
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateAlignedSharedMemoryBuffer ENDP
PUBLIC mfproxy_MFCreateAsyncResult
mfproxy_MFCreateAsyncResult PROC
    mov rax, qword ptr [g_mfplat_procs + 400]
    test rax, rax
    jz slow_50
    jmp rax
slow_50:
    mov eax, 50
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateAsyncResult ENDP
PUBLIC mfproxy_MFCreateAttributes
mfproxy_MFCreateAttributes PROC
    mov rax, qword ptr [g_mfplat_procs + 408]
    test rax, rax
    jz slow_51
    jmp rax
slow_51:
    mov eax, 51
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateAttributes ENDP
PUBLIC mfproxy_MFCreateAudioMediaType
mfproxy_MFCreateAudioMediaType PROC
    mov rax, qword ptr [g_mfplat_procs + 416]
    test rax, rax
    jz slow_52
    jmp rax
slow_52:
    mov eax, 52
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateAudioMediaType ENDP
PUBLIC mfproxy_MFCreateByteStreamHandlerAppServiceActivate
mfproxy_MFCreateByteStreamHandlerAppServiceActivate PROC
    mov rax, qword ptr [g_mfplat_procs + 424]
    test rax, rax
    jz slow_53
    jmp rax
slow_53:
    mov eax, 53
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateByteStreamHandlerAppServiceActivate ENDP
PUBLIC mfproxy_MFCreateByteStreamHandlerInprocActivate
mfproxy_MFCreateByteStreamHandlerInprocActivate PROC
    mov rax, qword ptr [g_mfplat_procs + 432]
    test rax, rax
    jz slow_54
    jmp rax
slow_54:
    mov eax, 54
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateByteStreamHandlerInprocActivate ENDP
PUBLIC mfproxy_MFCreateCollection
mfproxy_MFCreateCollection PROC
    mov rax, qword ptr [g_mfplat_procs + 440]
    test rax, rax
    jz slow_55
    jmp rax
slow_55:
    mov eax, 55
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateCollection ENDP
PUBLIC mfproxy_MFCreateContentDecryptorContext
mfproxy_MFCreateContentDecryptorContext PROC
    mov rax, qword ptr [g_mfplat_procs + 448]
    test rax, rax
    jz slow_56
    jmp rax
slow_56:
    mov eax, 56
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateContentDecryptorContext ENDP
PUBLIC mfproxy_MFCreateContentProtectionDevice
mfproxy_MFCreateContentProtectionDevice PROC
    mov rax, qword ptr [g_mfplat_procs + 456]
    test rax, rax
    jz slow_57
    jmp rax
slow_57:
    mov eax, 57
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateContentProtectionDevice ENDP
PUBLIC mfproxy_MFCreateD3D12SynchronizationObject
mfproxy_MFCreateD3D12SynchronizationObject PROC
    mov rax, qword ptr [g_mfplat_procs + 464]
    test rax, rax
    jz slow_58
    jmp rax
slow_58:
    mov eax, 58
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateD3D12SynchronizationObject ENDP
PUBLIC mfproxy_MFCreateDXGICrossAdapterBuffer
mfproxy_MFCreateDXGICrossAdapterBuffer PROC
    mov rax, qword ptr [g_mfplat_procs + 472]
    test rax, rax
    jz slow_59
    jmp rax
slow_59:
    mov eax, 59
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateDXGICrossAdapterBuffer ENDP
PUBLIC mfproxy_MFCreateDXGIDeviceManager
mfproxy_MFCreateDXGIDeviceManager PROC
    mov rax, qword ptr [g_mfplat_procs + 480]
    test rax, rax
    jz slow_60
    jmp rax
slow_60:
    mov eax, 60
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateDXGIDeviceManager ENDP
PUBLIC mfproxy_MFCreateDXGISurfaceBuffer
mfproxy_MFCreateDXGISurfaceBuffer PROC
    mov rax, qword ptr [g_mfplat_procs + 488]
    test rax, rax
    jz slow_61
    jmp rax
slow_61:
    mov eax, 61
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateDXGISurfaceBuffer ENDP
PUBLIC mfproxy_MFCreateDXSurfaceBuffer
mfproxy_MFCreateDXSurfaceBuffer PROC
    mov rax, qword ptr [g_mfplat_procs + 496]
    test rax, rax
    jz slow_62
    jmp rax
slow_62:
    mov eax, 62
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateDXSurfaceBuffer ENDP
PUBLIC mfproxy_MFCreateEMEStoreObject
mfproxy_MFCreateEMEStoreObject PROC
    mov rax, qword ptr [g_mfplat_procs + 504]
    test rax, rax
    jz slow_63
    jmp rax
slow_63:
    mov eax, 63
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateEMEStoreObject ENDP
PUBLIC mfproxy_MFCreateEventQueue
mfproxy_MFCreateEventQueue PROC
    mov rax, qword ptr [g_mfplat_procs + 512]
    test rax, rax
    jz slow_64
    jmp rax
slow_64:
    mov eax, 64
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateEventQueue ENDP
PUBLIC mfproxy_MFCreateFile
mfproxy_MFCreateFile PROC
    mov rax, qword ptr [g_mfplat_procs + 520]
    test rax, rax
    jz slow_65
    jmp rax
slow_65:
    mov eax, 65
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateFile ENDP
PUBLIC mfproxy_MFCreateFileFromHandle
mfproxy_MFCreateFileFromHandle PROC
    mov rax, qword ptr [g_mfplat_procs + 528]
    test rax, rax
    jz slow_66
    jmp rax
slow_66:
    mov eax, 66
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateFileFromHandle ENDP
PUBLIC mfproxy_MFCreateLegacyMediaBufferOnMFMediaBuffer
mfproxy_MFCreateLegacyMediaBufferOnMFMediaBuffer PROC
    mov rax, qword ptr [g_mfplat_procs + 536]
    test rax, rax
    jz slow_67
    jmp rax
slow_67:
    mov eax, 67
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateLegacyMediaBufferOnMFMediaBuffer ENDP
PUBLIC mfproxy_MFCreateMFByteStreamOnIStreamWithFlags
mfproxy_MFCreateMFByteStreamOnIStreamWithFlags PROC
    mov rax, qword ptr [g_mfplat_procs + 544]
    test rax, rax
    jz slow_68
    jmp rax
slow_68:
    mov eax, 68
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMFByteStreamOnIStreamWithFlags ENDP
PUBLIC mfproxy_MFCreateMFByteStreamOnStreamEx
mfproxy_MFCreateMFByteStreamOnStreamEx PROC
    mov rax, qword ptr [g_mfplat_procs + 560]
    test rax, rax
    jz slow_70
    jmp rax
slow_70:
    mov eax, 70
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMFByteStreamOnStreamEx ENDP
PUBLIC mfproxy_MFCreateMFByteStreamWrapper
mfproxy_MFCreateMFByteStreamWrapper PROC
    mov rax, qword ptr [g_mfplat_procs + 568]
    test rax, rax
    jz slow_71
    jmp rax
slow_71:
    mov eax, 71
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMFByteStreamWrapper ENDP
PUBLIC mfproxy_MFCreateMFVideoFormatFromMFMediaType
mfproxy_MFCreateMFVideoFormatFromMFMediaType PROC
    mov rax, qword ptr [g_mfplat_procs + 576]
    test rax, rax
    jz slow_72
    jmp rax
slow_72:
    mov eax, 72
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMFVideoFormatFromMFMediaType ENDP
PUBLIC mfproxy_MFCreateMediaBufferFromMediaType
mfproxy_MFCreateMediaBufferFromMediaType PROC
    mov rax, qword ptr [g_mfplat_procs + 584]
    test rax, rax
    jz slow_73
    jmp rax
slow_73:
    mov eax, 73
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMediaBufferFromMediaType ENDP
PUBLIC mfproxy_MFCreateMediaBufferWrapper
mfproxy_MFCreateMediaBufferWrapper PROC
    mov rax, qword ptr [g_mfplat_procs + 592]
    test rax, rax
    jz slow_74
    jmp rax
slow_74:
    mov eax, 74
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMediaBufferWrapper ENDP
PUBLIC mfproxy_MFCreateMediaEvent
mfproxy_MFCreateMediaEvent PROC
    mov rax, qword ptr [g_mfplat_procs + 600]
    test rax, rax
    jz slow_75
    jmp rax
slow_75:
    mov eax, 75
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMediaEvent ENDP
PUBLIC mfproxy_MFCreateMediaEventResult
mfproxy_MFCreateMediaEventResult PROC
    mov rax, qword ptr [g_mfplat_procs + 608]
    test rax, rax
    jz slow_76
    jmp rax
slow_76:
    mov eax, 76
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMediaEventResult ENDP
PUBLIC mfproxy_MFCreateMediaExtensionActivate
mfproxy_MFCreateMediaExtensionActivate PROC
    mov rax, qword ptr [g_mfplat_procs + 616]
    test rax, rax
    jz slow_77
    jmp rax
slow_77:
    mov eax, 77
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMediaExtensionActivate ENDP
PUBLIC mfproxy_MFCreateMediaExtensionActivateNoInit
mfproxy_MFCreateMediaExtensionActivateNoInit PROC
    mov rax, qword ptr [g_mfplat_procs + 624]
    test rax, rax
    jz slow_78
    jmp rax
slow_78:
    mov eax, 78
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMediaExtensionActivateNoInit ENDP
PUBLIC mfproxy_MFCreateMediaExtensionAppServiceActivate
mfproxy_MFCreateMediaExtensionAppServiceActivate PROC
    mov rax, qword ptr [g_mfplat_procs + 632]
    test rax, rax
    jz slow_79
    jmp rax
slow_79:
    mov eax, 79
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMediaExtensionAppServiceActivate ENDP
PUBLIC mfproxy_MFCreateMediaExtensionInprocActivate
mfproxy_MFCreateMediaExtensionInprocActivate PROC
    mov rax, qword ptr [g_mfplat_procs + 640]
    test rax, rax
    jz slow_80
    jmp rax
slow_80:
    mov eax, 80
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMediaExtensionInprocActivate ENDP
PUBLIC mfproxy_MFCreateMediaType
mfproxy_MFCreateMediaType PROC
    mov rax, qword ptr [g_mfplat_procs + 648]
    test rax, rax
    jz slow_81
    jmp rax
slow_81:
    mov eax, 81
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMediaType ENDP
PUBLIC mfproxy_MFCreateMediaTypeFromProperties
mfproxy_MFCreateMediaTypeFromProperties PROC
    mov rax, qword ptr [g_mfplat_procs + 656]
    test rax, rax
    jz slow_82
    jmp rax
slow_82:
    mov eax, 82
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMediaTypeFromProperties ENDP
PUBLIC mfproxy_MFCreateMediaTypeFromRepresentation
mfproxy_MFCreateMediaTypeFromRepresentation PROC
    mov rax, qword ptr [g_mfplat_procs + 664]
    test rax, rax
    jz slow_83
    jmp rax
slow_83:
    mov eax, 83
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMediaTypeFromRepresentation ENDP
PUBLIC mfproxy_MFCreateMemoryBuffer
mfproxy_MFCreateMemoryBuffer PROC
    mov rax, qword ptr [g_mfplat_procs + 672]
    test rax, rax
    jz slow_84
    jmp rax
slow_84:
    mov eax, 84
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMemoryBuffer ENDP
PUBLIC mfproxy_MFCreateMemoryBufferFromRawBuffer
mfproxy_MFCreateMemoryBufferFromRawBuffer PROC
    mov rax, qword ptr [g_mfplat_procs + 680]
    test rax, rax
    jz slow_85
    jmp rax
slow_85:
    mov eax, 85
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMemoryBufferFromRawBuffer ENDP
PUBLIC mfproxy_MFCreateMemoryStream
mfproxy_MFCreateMemoryStream PROC
    mov rax, qword ptr [g_mfplat_procs + 688]
    test rax, rax
    jz slow_86
    jmp rax
slow_86:
    mov eax, 86
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMemoryStream ENDP
PUBLIC mfproxy_MFCreateMuxStreamAttributes
mfproxy_MFCreateMuxStreamAttributes PROC
    mov rax, qword ptr [g_mfplat_procs + 696]
    test rax, rax
    jz slow_87
    jmp rax
slow_87:
    mov eax, 87
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMuxStreamAttributes ENDP
PUBLIC mfproxy_MFCreateMuxStreamMediaType
mfproxy_MFCreateMuxStreamMediaType PROC
    mov rax, qword ptr [g_mfplat_procs + 704]
    test rax, rax
    jz slow_88
    jmp rax
slow_88:
    mov eax, 88
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMuxStreamMediaType ENDP
PUBLIC mfproxy_MFCreateMuxStreamSample
mfproxy_MFCreateMuxStreamSample PROC
    mov rax, qword ptr [g_mfplat_procs + 712]
    test rax, rax
    jz slow_89
    jmp rax
slow_89:
    mov eax, 89
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateMuxStreamSample ENDP
PUBLIC mfproxy_MFCreateOOPMFTProxy
mfproxy_MFCreateOOPMFTProxy PROC
    mov rax, qword ptr [g_mfplat_procs + 720]
    test rax, rax
    jz slow_90
    jmp rax
slow_90:
    mov eax, 90
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateOOPMFTProxy ENDP
PUBLIC mfproxy_MFCreateOOPMFTRemote
mfproxy_MFCreateOOPMFTRemote PROC
    mov rax, qword ptr [g_mfplat_procs + 728]
    test rax, rax
    jz slow_91
    jmp rax
slow_91:
    mov eax, 91
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateOOPMFTRemote ENDP
PUBLIC mfproxy_MFCreatePathFromURL
mfproxy_MFCreatePathFromURL PROC
    mov rax, qword ptr [g_mfplat_procs + 736]
    test rax, rax
    jz slow_92
    jmp rax
slow_92:
    mov eax, 92
    jmp mfplat_lazy_dispatch
mfproxy_MFCreatePathFromURL ENDP
PUBLIC mfproxy_MFCreatePresentationDescriptor
mfproxy_MFCreatePresentationDescriptor PROC
    mov rax, qword ptr [g_mfplat_procs + 744]
    test rax, rax
    jz slow_93
    jmp rax
slow_93:
    mov eax, 93
    jmp mfplat_lazy_dispatch
mfproxy_MFCreatePresentationDescriptor ENDP
PUBLIC mfproxy_MFCreatePropertiesFromMediaType
mfproxy_MFCreatePropertiesFromMediaType PROC
    mov rax, qword ptr [g_mfplat_procs + 752]
    test rax, rax
    jz slow_94
    jmp rax
slow_94:
    mov eax, 94
    jmp mfplat_lazy_dispatch
mfproxy_MFCreatePropertiesFromMediaType ENDP
PUBLIC mfproxy_MFCreateReusableByteStream
mfproxy_MFCreateReusableByteStream PROC
    mov rax, qword ptr [g_mfplat_procs + 760]
    test rax, rax
    jz slow_95
    jmp rax
slow_95:
    mov eax, 95
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateReusableByteStream ENDP
PUBLIC mfproxy_MFCreateReusableByteStreamWithSharedLock
mfproxy_MFCreateReusableByteStreamWithSharedLock PROC
    mov rax, qword ptr [g_mfplat_procs + 768]
    test rax, rax
    jz slow_96
    jmp rax
slow_96:
    mov eax, 96
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateReusableByteStreamWithSharedLock ENDP
PUBLIC mfproxy_MFCreateSample
mfproxy_MFCreateSample PROC
    mov rax, qword ptr [g_mfplat_procs + 776]
    test rax, rax
    jz slow_97
    jmp rax
slow_97:
    mov eax, 97
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateSample ENDP
PUBLIC mfproxy_MFCreateSecureBufferAllocator
mfproxy_MFCreateSecureBufferAllocator PROC
    mov rax, qword ptr [g_mfplat_procs + 784]
    test rax, rax
    jz slow_98
    jmp rax
slow_98:
    mov eax, 98
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateSecureBufferAllocator ENDP
PUBLIC mfproxy_MFCreateSharedMemoryMediaBufferFromMediaType
mfproxy_MFCreateSharedMemoryMediaBufferFromMediaType PROC
    mov rax, qword ptr [g_mfplat_procs + 792]
    test rax, rax
    jz slow_99
    jmp rax
slow_99:
    mov eax, 99
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateSharedMemoryMediaBufferFromMediaType ENDP
PUBLIC mfproxy_MFCreateSocket
mfproxy_MFCreateSocket PROC
    mov rax, qword ptr [g_mfplat_procs + 800]
    test rax, rax
    jz slow_100
    jmp rax
slow_100:
    mov eax, 100
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateSocket ENDP
PUBLIC mfproxy_MFCreateSocketListener
mfproxy_MFCreateSocketListener PROC
    mov rax, qword ptr [g_mfplat_procs + 808]
    test rax, rax
    jz slow_101
    jmp rax
slow_101:
    mov eax, 101
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateSocketListener ENDP
PUBLIC mfproxy_MFCreateSourceResolver
mfproxy_MFCreateSourceResolver PROC
    mov rax, qword ptr [g_mfplat_procs + 816]
    test rax, rax
    jz slow_102
    jmp rax
slow_102:
    mov eax, 102
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateSourceResolver ENDP
PUBLIC mfproxy_MFCreateSourceResolverInternal
mfproxy_MFCreateSourceResolverInternal PROC
    mov rax, qword ptr [g_mfplat_procs + 824]
    test rax, rax
    jz slow_103
    jmp rax
slow_103:
    mov eax, 103
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateSourceResolverInternal ENDP
PUBLIC mfproxy_MFCreateStagingSurfaceWrapper
mfproxy_MFCreateStagingSurfaceWrapper PROC
    mov rax, qword ptr [g_mfplat_procs + 832]
    test rax, rax
    jz slow_104
    jmp rax
slow_104:
    mov eax, 104
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateStagingSurfaceWrapper ENDP
PUBLIC mfproxy_MFCreateStreamDescriptor
mfproxy_MFCreateStreamDescriptor PROC
    mov rax, qword ptr [g_mfplat_procs + 840]
    test rax, rax
    jz slow_105
    jmp rax
slow_105:
    mov eax, 105
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateStreamDescriptor ENDP
PUBLIC mfproxy_MFCreateStreamOnMFByteStream
mfproxy_MFCreateStreamOnMFByteStream PROC
    mov rax, qword ptr [g_mfplat_procs + 848]
    test rax, rax
    jz slow_106
    jmp rax
slow_106:
    mov eax, 106
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateStreamOnMFByteStream ENDP
PUBLIC mfproxy_MFCreateStreamOnMFByteStreamEx
mfproxy_MFCreateStreamOnMFByteStreamEx PROC
    mov rax, qword ptr [g_mfplat_procs + 856]
    test rax, rax
    jz slow_107
    jmp rax
slow_107:
    mov eax, 107
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateStreamOnMFByteStreamEx ENDP
PUBLIC mfproxy_MFCreateSystemTimeSource
mfproxy_MFCreateSystemTimeSource PROC
    mov rax, qword ptr [g_mfplat_procs + 864]
    test rax, rax
    jz slow_108
    jmp rax
slow_108:
    mov eax, 108
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateSystemTimeSource ENDP
PUBLIC mfproxy_MFCreateTelemetrySession
mfproxy_MFCreateTelemetrySession PROC
    mov rax, qword ptr [g_mfplat_procs + 872]
    test rax, rax
    jz slow_109
    jmp rax
slow_109:
    mov eax, 109
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateTelemetrySession ENDP
PUBLIC mfproxy_MFCreateTempFile
mfproxy_MFCreateTempFile PROC
    mov rax, qword ptr [g_mfplat_procs + 880]
    test rax, rax
    jz slow_110
    jmp rax
slow_110:
    mov eax, 110
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateTempFile ENDP
PUBLIC mfproxy_MFCreateTrackedSample
mfproxy_MFCreateTrackedSample PROC
    mov rax, qword ptr [g_mfplat_procs + 888]
    test rax, rax
    jz slow_111
    jmp rax
slow_111:
    mov eax, 111
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateTrackedSample ENDP
PUBLIC mfproxy_MFCreateTransformActivate
mfproxy_MFCreateTransformActivate PROC
    mov rax, qword ptr [g_mfplat_procs + 896]
    test rax, rax
    jz slow_112
    jmp rax
slow_112:
    mov eax, 112
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateTransformActivate ENDP
PUBLIC mfproxy_MFCreateURLFromPath
mfproxy_MFCreateURLFromPath PROC
    mov rax, qword ptr [g_mfplat_procs + 904]
    test rax, rax
    jz slow_113
    jmp rax
slow_113:
    mov eax, 113
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateURLFromPath ENDP
PUBLIC mfproxy_MFCreateUdpSockets
mfproxy_MFCreateUdpSockets PROC
    mov rax, qword ptr [g_mfplat_procs + 912]
    test rax, rax
    jz slow_114
    jmp rax
slow_114:
    mov eax, 114
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateUdpSockets ENDP
PUBLIC mfproxy_MFCreateVideoDecryptorContext
mfproxy_MFCreateVideoDecryptorContext PROC
    mov rax, qword ptr [g_mfplat_procs + 920]
    test rax, rax
    jz slow_115
    jmp rax
slow_115:
    mov eax, 115
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateVideoDecryptorContext ENDP
PUBLIC mfproxy_MFCreateVideoMediaType
mfproxy_MFCreateVideoMediaType PROC
    mov rax, qword ptr [g_mfplat_procs + 928]
    test rax, rax
    jz slow_116
    jmp rax
slow_116:
    mov eax, 116
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateVideoMediaType ENDP
PUBLIC mfproxy_MFCreateVideoMediaTypeFromBitMapInfoHeader
mfproxy_MFCreateVideoMediaTypeFromBitMapInfoHeader PROC
    mov rax, qword ptr [g_mfplat_procs + 936]
    test rax, rax
    jz slow_117
    jmp rax
slow_117:
    mov eax, 117
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateVideoMediaTypeFromBitMapInfoHeader ENDP
PUBLIC mfproxy_MFCreateVideoMediaTypeFromBitMapInfoHeaderEx
mfproxy_MFCreateVideoMediaTypeFromBitMapInfoHeaderEx PROC
    mov rax, qword ptr [g_mfplat_procs + 944]
    test rax, rax
    jz slow_118
    jmp rax
slow_118:
    mov eax, 118
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateVideoMediaTypeFromBitMapInfoHeaderEx ENDP
PUBLIC mfproxy_MFCreateVideoMediaTypeFromSubtype
mfproxy_MFCreateVideoMediaTypeFromSubtype PROC
    mov rax, qword ptr [g_mfplat_procs + 952]
    test rax, rax
    jz slow_119
    jmp rax
slow_119:
    mov eax, 119
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateVideoMediaTypeFromSubtype ENDP
PUBLIC mfproxy_MFCreateVideoMediaTypeFromVideoInfoHeader
mfproxy_MFCreateVideoMediaTypeFromVideoInfoHeader PROC
    mov rax, qword ptr [g_mfplat_procs + 960]
    test rax, rax
    jz slow_120
    jmp rax
slow_120:
    mov eax, 120
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateVideoMediaTypeFromVideoInfoHeader ENDP
PUBLIC mfproxy_MFCreateVideoMediaTypeFromVideoInfoHeader2
mfproxy_MFCreateVideoMediaTypeFromVideoInfoHeader2 PROC
    mov rax, qword ptr [g_mfplat_procs + 968]
    test rax, rax
    jz slow_121
    jmp rax
slow_121:
    mov eax, 121
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateVideoMediaTypeFromVideoInfoHeader2 ENDP
PUBLIC mfproxy_MFCreateVideoSampleAllocatorEx
mfproxy_MFCreateVideoSampleAllocatorEx PROC
    mov rax, qword ptr [g_mfplat_procs + 976]
    test rax, rax
    jz slow_122
    jmp rax
slow_122:
    mov eax, 122
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateVideoSampleAllocatorEx ENDP
PUBLIC mfproxy_MFCreateWICBitmapBuffer
mfproxy_MFCreateWICBitmapBuffer PROC
    mov rax, qword ptr [g_mfplat_procs + 984]
    test rax, rax
    jz slow_123
    jmp rax
slow_123:
    mov eax, 123
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateWICBitmapBuffer ENDP
PUBLIC mfproxy_MFCreateWICDecoderProxy
mfproxy_MFCreateWICDecoderProxy PROC
    mov rax, qword ptr [g_mfplat_procs + 992]
    test rax, rax
    jz slow_124
    jmp rax
slow_124:
    mov eax, 124
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateWICDecoderProxy ENDP
PUBLIC mfproxy_MFCreateWaveFormatExFromMFMediaType
mfproxy_MFCreateWaveFormatExFromMFMediaType PROC
    mov rax, qword ptr [g_mfplat_procs + 1000]
    test rax, rax
    jz slow_125
    jmp rax
slow_125:
    mov eax, 125
    jmp mfplat_lazy_dispatch
mfproxy_MFCreateWaveFormatExFromMFMediaType ENDP
PUBLIC mfproxy_MFDeserializeAttributesFromStream
mfproxy_MFDeserializeAttributesFromStream PROC
    mov rax, qword ptr [g_mfplat_procs + 1008]
    test rax, rax
    jz slow_126
    jmp rax
slow_126:
    mov eax, 126
    jmp mfplat_lazy_dispatch
mfproxy_MFDeserializeAttributesFromStream ENDP
PUBLIC mfproxy_MFDeserializeEvent
mfproxy_MFDeserializeEvent PROC
    mov rax, qword ptr [g_mfplat_procs + 1016]
    test rax, rax
    jz slow_127
    jmp rax
slow_127:
    mov eax, 127
    jmp mfplat_lazy_dispatch
mfproxy_MFDeserializeEvent ENDP
PUBLIC mfproxy_MFDeserializeMediaTypeFromStream
mfproxy_MFDeserializeMediaTypeFromStream PROC
    mov rax, qword ptr [g_mfplat_procs + 1024]
    test rax, rax
    jz slow_128
    jmp rax
slow_128:
    mov eax, 128
    jmp mfplat_lazy_dispatch
mfproxy_MFDeserializeMediaTypeFromStream ENDP
PUBLIC mfproxy_MFDeserializePresentationDescriptor
mfproxy_MFDeserializePresentationDescriptor PROC
    mov rax, qword ptr [g_mfplat_procs + 1032]
    test rax, rax
    jz slow_129
    jmp rax
slow_129:
    mov eax, 129
    jmp mfplat_lazy_dispatch
mfproxy_MFDeserializePresentationDescriptor ENDP
PUBLIC mfproxy_MFEndCreateFile
mfproxy_MFEndCreateFile PROC
    mov rax, qword ptr [g_mfplat_procs + 1040]
    test rax, rax
    jz slow_130
    jmp rax
slow_130:
    mov eax, 130
    jmp mfplat_lazy_dispatch
mfproxy_MFEndCreateFile ENDP
PUBLIC mfproxy_MFEndGetHostByName
mfproxy_MFEndGetHostByName PROC
    mov rax, qword ptr [g_mfplat_procs + 1048]
    test rax, rax
    jz slow_131
    jmp rax
slow_131:
    mov eax, 131
    jmp mfplat_lazy_dispatch
mfproxy_MFEndGetHostByName ENDP
PUBLIC mfproxy_MFEndRegisterWorkQueueWithMMCSS
mfproxy_MFEndRegisterWorkQueueWithMMCSS PROC
    mov rax, qword ptr [g_mfplat_procs + 1056]
    test rax, rax
    jz slow_132
    jmp rax
slow_132:
    mov eax, 132
    jmp mfplat_lazy_dispatch
mfproxy_MFEndRegisterWorkQueueWithMMCSS ENDP
PUBLIC mfproxy_MFEndUnregisterWorkQueueWithMMCSS
mfproxy_MFEndUnregisterWorkQueueWithMMCSS PROC
    mov rax, qword ptr [g_mfplat_procs + 1064]
    test rax, rax
    jz slow_133
    jmp rax
slow_133:
    mov eax, 133
    jmp mfplat_lazy_dispatch
mfproxy_MFEndUnregisterWorkQueueWithMMCSS ENDP
PUBLIC mfproxy_MFFrameRateToAverageTimePerFrame
mfproxy_MFFrameRateToAverageTimePerFrame PROC
    mov rax, qword ptr [g_mfplat_procs + 1072]
    test rax, rax
    jz slow_134
    jmp rax
slow_134:
    mov eax, 134
    jmp mfplat_lazy_dispatch
mfproxy_MFFrameRateToAverageTimePerFrame ENDP
PUBLIC mfproxy_MFFreeAdaptersAddresses
mfproxy_MFFreeAdaptersAddresses PROC
    mov rax, qword ptr [g_mfplat_procs + 1080]
    test rax, rax
    jz slow_135
    jmp rax
slow_135:
    mov eax, 135
    jmp mfplat_lazy_dispatch
mfproxy_MFFreeAdaptersAddresses ENDP
PUBLIC mfproxy_MFGetAdaptersAddresses
mfproxy_MFGetAdaptersAddresses PROC
    mov rax, qword ptr [g_mfplat_procs + 1088]
    test rax, rax
    jz slow_136
    jmp rax
slow_136:
    mov eax, 136
    jmp mfplat_lazy_dispatch
mfproxy_MFGetAdaptersAddresses ENDP
PUBLIC mfproxy_MFGetAttributesAsBlob
mfproxy_MFGetAttributesAsBlob PROC
    mov rax, qword ptr [g_mfplat_procs + 1096]
    test rax, rax
    jz slow_137
    jmp rax
slow_137:
    mov eax, 137
    jmp mfplat_lazy_dispatch
mfproxy_MFGetAttributesAsBlob ENDP
PUBLIC mfproxy_MFGetAttributesAsBlobSize
mfproxy_MFGetAttributesAsBlobSize PROC
    mov rax, qword ptr [g_mfplat_procs + 1104]
    test rax, rax
    jz slow_138
    jmp rax
slow_138:
    mov eax, 138
    jmp mfplat_lazy_dispatch
mfproxy_MFGetAttributesAsBlobSize ENDP
PUBLIC mfproxy_MFGetCallStackTracingWeakReference
mfproxy_MFGetCallStackTracingWeakReference PROC
    mov rax, qword ptr [g_mfplat_procs + 1112]
    test rax, rax
    jz slow_139
    jmp rax
slow_139:
    mov eax, 139
    jmp mfplat_lazy_dispatch
mfproxy_MFGetCallStackTracingWeakReference ENDP
PUBLIC mfproxy_MFGetConfigurationDWORD
mfproxy_MFGetConfigurationDWORD PROC
    mov rax, qword ptr [g_mfplat_procs + 1120]
    test rax, rax
    jz slow_140
    jmp rax
slow_140:
    mov eax, 140
    jmp mfplat_lazy_dispatch
mfproxy_MFGetConfigurationDWORD ENDP
PUBLIC mfproxy_MFGetConfigurationPolicy
mfproxy_MFGetConfigurationPolicy PROC
    mov rax, qword ptr [g_mfplat_procs + 1128]
    test rax, rax
    jz slow_141
    jmp rax
slow_141:
    mov eax, 141
    jmp mfplat_lazy_dispatch
mfproxy_MFGetConfigurationPolicy ENDP
PUBLIC mfproxy_MFGetConfigurationStore
mfproxy_MFGetConfigurationStore PROC
    mov rax, qword ptr [g_mfplat_procs + 1136]
    test rax, rax
    jz slow_142
    jmp rax
slow_142:
    mov eax, 142
    jmp mfplat_lazy_dispatch
mfproxy_MFGetConfigurationStore ENDP
PUBLIC mfproxy_MFGetConfigurationString
mfproxy_MFGetConfigurationString PROC
    mov rax, qword ptr [g_mfplat_procs + 1144]
    test rax, rax
    jz slow_143
    jmp rax
slow_143:
    mov eax, 143
    jmp mfplat_lazy_dispatch
mfproxy_MFGetConfigurationString ENDP
PUBLIC mfproxy_MFGetContentProtectionSystemCLSID
mfproxy_MFGetContentProtectionSystemCLSID PROC
    mov rax, qword ptr [g_mfplat_procs + 1152]
    test rax, rax
    jz slow_144
    jmp rax
slow_144:
    mov eax, 144
    jmp mfplat_lazy_dispatch
mfproxy_MFGetContentProtectionSystemCLSID ENDP
PUBLIC mfproxy_MFGetDXGIDeviceManageMode
mfproxy_MFGetDXGIDeviceManageMode PROC
    mov rax, qword ptr [g_mfplat_procs + 1160]
    test rax, rax
    jz slow_145
    jmp rax
slow_145:
    mov eax, 145
    jmp mfplat_lazy_dispatch
mfproxy_MFGetDXGIDeviceManageMode ENDP
PUBLIC mfproxy_MFGetMFTMerit
mfproxy_MFGetMFTMerit PROC
    mov rax, qword ptr [g_mfplat_procs + 1168]
    test rax, rax
    jz slow_146
    jmp rax
slow_146:
    mov eax, 146
    jmp mfplat_lazy_dispatch
mfproxy_MFGetMFTMerit ENDP
PUBLIC mfproxy_MFGetNumericNameFromSockaddr
mfproxy_MFGetNumericNameFromSockaddr PROC
    mov rax, qword ptr [g_mfplat_procs + 1176]
    test rax, rax
    jz slow_147
    jmp rax
slow_147:
    mov eax, 147
    jmp mfplat_lazy_dispatch
mfproxy_MFGetNumericNameFromSockaddr ENDP
PUBLIC mfproxy_MFGetPlaneSize
mfproxy_MFGetPlaneSize PROC
    mov rax, qword ptr [g_mfplat_procs + 1184]
    test rax, rax
    jz slow_148
    jmp rax
slow_148:
    mov eax, 148
    jmp mfplat_lazy_dispatch
mfproxy_MFGetPlaneSize ENDP
PUBLIC mfproxy_MFGetPluginControl
mfproxy_MFGetPluginControl PROC
    mov rax, qword ptr [g_mfplat_procs + 1192]
    test rax, rax
    jz slow_149
    jmp rax
slow_149:
    mov eax, 149
    jmp mfplat_lazy_dispatch
mfproxy_MFGetPluginControl ENDP
PUBLIC mfproxy_MFGetSockaddrFromNumericName
mfproxy_MFGetSockaddrFromNumericName PROC
    mov rax, qword ptr [g_mfplat_procs + 1200]
    test rax, rax
    jz slow_150
    jmp rax
slow_150:
    mov eax, 150
    jmp mfplat_lazy_dispatch
mfproxy_MFGetSockaddrFromNumericName ENDP
PUBLIC mfproxy_MFGetStrideForBitmapInfoHeader
mfproxy_MFGetStrideForBitmapInfoHeader PROC
    mov rax, qword ptr [g_mfplat_procs + 1208]
    test rax, rax
    jz slow_151
    jmp rax
slow_151:
    mov eax, 151
    jmp mfplat_lazy_dispatch
mfproxy_MFGetStrideForBitmapInfoHeader ENDP
PUBLIC mfproxy_MFGetSupportedMimeTypes
mfproxy_MFGetSupportedMimeTypes PROC
    mov rax, qword ptr [g_mfplat_procs + 1216]
    test rax, rax
    jz slow_152
    jmp rax
slow_152:
    mov eax, 152
    jmp mfplat_lazy_dispatch
mfproxy_MFGetSupportedMimeTypes ENDP
PUBLIC mfproxy_MFGetSupportedSchemes
mfproxy_MFGetSupportedSchemes PROC
    mov rax, qword ptr [g_mfplat_procs + 1224]
    test rax, rax
    jz slow_153
    jmp rax
slow_153:
    mov eax, 153
    jmp mfplat_lazy_dispatch
mfproxy_MFGetSupportedSchemes ENDP
PUBLIC mfproxy_MFGetSystemTime
mfproxy_MFGetSystemTime PROC
    mov rax, qword ptr [g_mfplat_procs + 1232]
    test rax, rax
    jz slow_154
    jmp rax
slow_154:
    mov eax, 154
    jmp mfplat_lazy_dispatch
mfproxy_MFGetSystemTime ENDP
PUBLIC mfproxy_MFGetTimerPeriodicity
mfproxy_MFGetTimerPeriodicity PROC
    mov rax, qword ptr [g_mfplat_procs + 1240]
    test rax, rax
    jz slow_155
    jmp rax
slow_155:
    mov eax, 155
    jmp mfplat_lazy_dispatch
mfproxy_MFGetTimerPeriodicity ENDP
PUBLIC mfproxy_MFGetUncompressedVideoFormat
mfproxy_MFGetUncompressedVideoFormat PROC
    mov rax, qword ptr [g_mfplat_procs + 1248]
    test rax, rax
    jz slow_156
    jmp rax
slow_156:
    mov eax, 156
    jmp mfplat_lazy_dispatch
mfproxy_MFGetUncompressedVideoFormat ENDP
PUBLIC mfproxy_MFGetWorkQueueMMCSSClass
mfproxy_MFGetWorkQueueMMCSSClass PROC
    mov rax, qword ptr [g_mfplat_procs + 1256]
    test rax, rax
    jz slow_157
    jmp rax
slow_157:
    mov eax, 157
    jmp mfplat_lazy_dispatch
mfproxy_MFGetWorkQueueMMCSSClass ENDP
PUBLIC mfproxy_MFGetWorkQueueMMCSSPriority
mfproxy_MFGetWorkQueueMMCSSPriority PROC
    mov rax, qword ptr [g_mfplat_procs + 1264]
    test rax, rax
    jz slow_158
    jmp rax
slow_158:
    mov eax, 158
    jmp mfplat_lazy_dispatch
mfproxy_MFGetWorkQueueMMCSSPriority ENDP
PUBLIC mfproxy_MFGetWorkQueueMMCSSTaskId
mfproxy_MFGetWorkQueueMMCSSTaskId PROC
    mov rax, qword ptr [g_mfplat_procs + 1272]
    test rax, rax
    jz slow_159
    jmp rax
slow_159:
    mov eax, 159
    jmp mfplat_lazy_dispatch
mfproxy_MFGetWorkQueueMMCSSTaskId ENDP
PUBLIC mfproxy_MFHasLocallyRegisteredByteStreamHandlers
mfproxy_MFHasLocallyRegisteredByteStreamHandlers PROC
    mov rax, qword ptr [g_mfplat_procs + 1280]
    test rax, rax
    jz slow_160
    jmp rax
slow_160:
    mov eax, 160
    jmp mfplat_lazy_dispatch
mfproxy_MFHasLocallyRegisteredByteStreamHandlers ENDP
PUBLIC mfproxy_MFHasLocallyRegisteredSchemeHandlers
mfproxy_MFHasLocallyRegisteredSchemeHandlers PROC
    mov rax, qword ptr [g_mfplat_procs + 1288]
    test rax, rax
    jz slow_161
    jmp rax
slow_161:
    mov eax, 161
    jmp mfplat_lazy_dispatch
mfproxy_MFHasLocallyRegisteredSchemeHandlers ENDP
PUBLIC mfproxy_MFHeapAlloc
mfproxy_MFHeapAlloc PROC
    mov rax, qword ptr [g_mfplat_procs + 1296]
    test rax, rax
    jz slow_162
    jmp rax
slow_162:
    mov eax, 162
    jmp mfplat_lazy_dispatch
mfproxy_MFHeapAlloc ENDP
PUBLIC mfproxy_MFHeapFree
mfproxy_MFHeapFree PROC
    mov rax, qword ptr [g_mfplat_procs + 1304]
    test rax, rax
    jz slow_163
    jmp rax
slow_163:
    mov eax, 163
    jmp mfplat_lazy_dispatch
mfproxy_MFHeapFree ENDP
PUBLIC mfproxy_MFInitAMMediaTypeFromMFMediaType
mfproxy_MFInitAMMediaTypeFromMFMediaType PROC
    mov rax, qword ptr [g_mfplat_procs + 1312]
    test rax, rax
    jz slow_164
    jmp rax
slow_164:
    mov eax, 164
    jmp mfplat_lazy_dispatch
mfproxy_MFInitAMMediaTypeFromMFMediaType ENDP
PUBLIC mfproxy_MFInitAttributesFromBlob
mfproxy_MFInitAttributesFromBlob PROC
    mov rax, qword ptr [g_mfplat_procs + 1320]
    test rax, rax
    jz slow_165
    jmp rax
slow_165:
    mov eax, 165
    jmp mfplat_lazy_dispatch
mfproxy_MFInitAttributesFromBlob ENDP
PUBLIC mfproxy_MFInitMediaTypeFromAMMediaType
mfproxy_MFInitMediaTypeFromAMMediaType PROC
    mov rax, qword ptr [g_mfplat_procs + 1328]
    test rax, rax
    jz slow_166
    jmp rax
slow_166:
    mov eax, 166
    jmp mfplat_lazy_dispatch
mfproxy_MFInitMediaTypeFromAMMediaType ENDP
PUBLIC mfproxy_MFInitMediaTypeFromMFVideoFormat
mfproxy_MFInitMediaTypeFromMFVideoFormat PROC
    mov rax, qword ptr [g_mfplat_procs + 1336]
    test rax, rax
    jz slow_167
    jmp rax
slow_167:
    mov eax, 167
    jmp mfplat_lazy_dispatch
mfproxy_MFInitMediaTypeFromMFVideoFormat ENDP
PUBLIC mfproxy_MFInitMediaTypeFromMPEG1VideoInfo
mfproxy_MFInitMediaTypeFromMPEG1VideoInfo PROC
    mov rax, qword ptr [g_mfplat_procs + 1344]
    test rax, rax
    jz slow_168
    jmp rax
slow_168:
    mov eax, 168
    jmp mfplat_lazy_dispatch
mfproxy_MFInitMediaTypeFromMPEG1VideoInfo ENDP
PUBLIC mfproxy_MFInitMediaTypeFromMPEG2VideoInfo
mfproxy_MFInitMediaTypeFromMPEG2VideoInfo PROC
    mov rax, qword ptr [g_mfplat_procs + 1352]
    test rax, rax
    jz slow_169
    jmp rax
slow_169:
    mov eax, 169
    jmp mfplat_lazy_dispatch
mfproxy_MFInitMediaTypeFromMPEG2VideoInfo ENDP
PUBLIC mfproxy_MFInitMediaTypeFromVideoInfoHeader
mfproxy_MFInitMediaTypeFromVideoInfoHeader PROC
    mov rax, qword ptr [g_mfplat_procs + 1360]
    test rax, rax
    jz slow_170
    jmp rax
slow_170:
    mov eax, 170
    jmp mfplat_lazy_dispatch
mfproxy_MFInitMediaTypeFromVideoInfoHeader ENDP
PUBLIC mfproxy_MFInitMediaTypeFromVideoInfoHeader2
mfproxy_MFInitMediaTypeFromVideoInfoHeader2 PROC
    mov rax, qword ptr [g_mfplat_procs + 1368]
    test rax, rax
    jz slow_171
    jmp rax
slow_171:
    mov eax, 171
    jmp mfplat_lazy_dispatch
mfproxy_MFInitMediaTypeFromVideoInfoHeader2 ENDP
PUBLIC mfproxy_MFInitMediaTypeFromWaveFormatEx
mfproxy_MFInitMediaTypeFromWaveFormatEx PROC
    mov rax, qword ptr [g_mfplat_procs + 1376]
    test rax, rax
    jz slow_172
    jmp rax
slow_172:
    mov eax, 172
    jmp mfplat_lazy_dispatch
mfproxy_MFInitMediaTypeFromWaveFormatEx ENDP
PUBLIC mfproxy_MFInitVideoFormat
mfproxy_MFInitVideoFormat PROC
    mov rax, qword ptr [g_mfplat_procs + 1384]
    test rax, rax
    jz slow_173
    jmp rax
slow_173:
    mov eax, 173
    jmp mfplat_lazy_dispatch
mfproxy_MFInitVideoFormat ENDP
PUBLIC mfproxy_MFInitVideoFormat_RGB
mfproxy_MFInitVideoFormat_RGB PROC
    mov rax, qword ptr [g_mfplat_procs + 1392]
    test rax, rax
    jz slow_174
    jmp rax
slow_174:
    mov eax, 174
    jmp mfplat_lazy_dispatch
mfproxy_MFInitVideoFormat_RGB ENDP
PUBLIC mfproxy_MFInvalidateMFTEnumCache
mfproxy_MFInvalidateMFTEnumCache PROC
    mov rax, qword ptr [g_mfplat_procs + 1400]
    test rax, rax
    jz slow_175
    jmp rax
slow_175:
    mov eax, 175
    jmp mfplat_lazy_dispatch
mfproxy_MFInvalidateMFTEnumCache ENDP
PUBLIC mfproxy_MFInvokeCallback
mfproxy_MFInvokeCallback PROC
    mov rax, qword ptr [g_mfplat_procs + 1408]
    test rax, rax
    jz slow_176
    jmp rax
slow_176:
    mov eax, 176
    jmp mfplat_lazy_dispatch
mfproxy_MFInvokeCallback ENDP
PUBLIC mfproxy_MFIsBottomUpFormat
mfproxy_MFIsBottomUpFormat PROC
    mov rax, qword ptr [g_mfplat_procs + 1416]
    test rax, rax
    jz slow_177
    jmp rax
slow_177:
    mov eax, 177
    jmp mfplat_lazy_dispatch
mfproxy_MFIsBottomUpFormat ENDP
PUBLIC mfproxy_MFIsContentProtectionDeviceSupported
mfproxy_MFIsContentProtectionDeviceSupported PROC
    mov rax, qword ptr [g_mfplat_procs + 1424]
    test rax, rax
    jz slow_178
    jmp rax
slow_178:
    mov eax, 178
    jmp mfplat_lazy_dispatch
mfproxy_MFIsContentProtectionDeviceSupported ENDP
PUBLIC mfproxy_MFIsLocallyRegisteredMimeType
mfproxy_MFIsLocallyRegisteredMimeType PROC
    mov rax, qword ptr [g_mfplat_procs + 1432]
    test rax, rax
    jz slow_179
    jmp rax
slow_179:
    mov eax, 179
    jmp mfplat_lazy_dispatch
mfproxy_MFIsLocallyRegisteredMimeType ENDP
PUBLIC mfproxy_MFIsLocallyRegisteredSchemeHandler
mfproxy_MFIsLocallyRegisteredSchemeHandler PROC
    mov rax, qword ptr [g_mfplat_procs + 1440]
    test rax, rax
    jz slow_180
    jmp rax
slow_180:
    mov eax, 180
    jmp mfplat_lazy_dispatch
mfproxy_MFIsLocallyRegisteredSchemeHandler ENDP
PUBLIC mfproxy_MFJoinWorkQueue
mfproxy_MFJoinWorkQueue PROC
    mov rax, qword ptr [g_mfplat_procs + 1448]
    test rax, rax
    jz slow_181
    jmp rax
slow_181:
    mov eax, 181
    jmp mfplat_lazy_dispatch
mfproxy_MFJoinWorkQueue ENDP
PUBLIC mfproxy_MFLockDXGIDeviceManager
mfproxy_MFLockDXGIDeviceManager PROC
    mov rax, qword ptr [g_mfplat_procs + 1456]
    test rax, rax
    jz slow_182
    jmp rax
slow_182:
    mov eax, 182
    jmp mfplat_lazy_dispatch
mfproxy_MFLockDXGIDeviceManager ENDP
PUBLIC mfproxy_MFLockPlatform
mfproxy_MFLockPlatform PROC
    mov rax, qword ptr [g_mfplat_procs + 1464]
    test rax, rax
    jz slow_183
    jmp rax
slow_183:
    mov eax, 183
    jmp mfplat_lazy_dispatch
mfproxy_MFLockPlatform ENDP
PUBLIC mfproxy_MFLockSharedWorkQueue
mfproxy_MFLockSharedWorkQueue PROC
    mov rax, qword ptr [g_mfplat_procs + 1472]
    test rax, rax
    jz slow_184
    jmp rax
slow_184:
    mov eax, 184
    jmp mfplat_lazy_dispatch
mfproxy_MFLockSharedWorkQueue ENDP
PUBLIC mfproxy_MFLockWorkQueue
mfproxy_MFLockWorkQueue PROC
    mov rax, qword ptr [g_mfplat_procs + 1480]
    test rax, rax
    jz slow_185
    jmp rax
slow_185:
    mov eax, 185
    jmp mfplat_lazy_dispatch
mfproxy_MFLockWorkQueue ENDP
PUBLIC mfproxy_MFMapDX9FormatToDXGIFormat
mfproxy_MFMapDX9FormatToDXGIFormat PROC
    mov rax, qword ptr [g_mfplat_procs + 1488]
    test rax, rax
    jz slow_186
    jmp rax
slow_186:
    mov eax, 186
    jmp mfplat_lazy_dispatch
mfproxy_MFMapDX9FormatToDXGIFormat ENDP
PUBLIC mfproxy_MFMapDXGIFormatToDX9Format
mfproxy_MFMapDXGIFormatToDX9Format PROC
    mov rax, qword ptr [g_mfplat_procs + 1496]
    test rax, rax
    jz slow_187
    jmp rax
slow_187:
    mov eax, 187
    jmp mfplat_lazy_dispatch
mfproxy_MFMapDXGIFormatToDX9Format ENDP
PUBLIC mfproxy_MFPutWaitingWorkItem
mfproxy_MFPutWaitingWorkItem PROC
    mov rax, qword ptr [g_mfplat_procs + 1504]
    test rax, rax
    jz slow_188
    jmp rax
slow_188:
    mov eax, 188
    jmp mfplat_lazy_dispatch
mfproxy_MFPutWaitingWorkItem ENDP
PUBLIC mfproxy_MFPutWorkItem
mfproxy_MFPutWorkItem PROC
    mov rax, qword ptr [g_mfplat_procs + 1512]
    test rax, rax
    jz slow_189
    jmp rax
slow_189:
    mov eax, 189
    jmp mfplat_lazy_dispatch
mfproxy_MFPutWorkItem ENDP
PUBLIC mfproxy_MFPutWorkItem2
mfproxy_MFPutWorkItem2 PROC
    mov rax, qword ptr [g_mfplat_procs + 1520]
    test rax, rax
    jz slow_190
    jmp rax
slow_190:
    mov eax, 190
    jmp mfplat_lazy_dispatch
mfproxy_MFPutWorkItem2 ENDP
PUBLIC mfproxy_MFPutWorkItemEx
mfproxy_MFPutWorkItemEx PROC
    mov rax, qword ptr [g_mfplat_procs + 1528]
    test rax, rax
    jz slow_191
    jmp rax
slow_191:
    mov eax, 191
    jmp mfplat_lazy_dispatch
mfproxy_MFPutWorkItemEx ENDP
PUBLIC mfproxy_MFPutWorkItemEx2
mfproxy_MFPutWorkItemEx2 PROC
    mov rax, qword ptr [g_mfplat_procs + 1536]
    test rax, rax
    jz slow_192
    jmp rax
slow_192:
    mov eax, 192
    jmp mfplat_lazy_dispatch
mfproxy_MFPutWorkItemEx2 ENDP
PUBLIC mfproxy_MFRegisterLocalByteStreamHandler
mfproxy_MFRegisterLocalByteStreamHandler PROC
    mov rax, qword ptr [g_mfplat_procs + 1544]
    test rax, rax
    jz slow_193
    jmp rax
slow_193:
    mov eax, 193
    jmp mfplat_lazy_dispatch
mfproxy_MFRegisterLocalByteStreamHandler ENDP
PUBLIC mfproxy_MFRegisterLocalSchemeHandler
mfproxy_MFRegisterLocalSchemeHandler PROC
    mov rax, qword ptr [g_mfplat_procs + 1552]
    test rax, rax
    jz slow_194
    jmp rax
slow_194:
    mov eax, 194
    jmp mfplat_lazy_dispatch
mfproxy_MFRegisterLocalSchemeHandler ENDP
PUBLIC mfproxy_MFRegisterPlatformWithMMCSS
mfproxy_MFRegisterPlatformWithMMCSS PROC
    mov rax, qword ptr [g_mfplat_procs + 1560]
    test rax, rax
    jz slow_195
    jmp rax
slow_195:
    mov eax, 195
    jmp mfplat_lazy_dispatch
mfproxy_MFRegisterPlatformWithMMCSS ENDP
PUBLIC mfproxy_MFRemovePeriodicCallback
mfproxy_MFRemovePeriodicCallback PROC
    mov rax, qword ptr [g_mfplat_procs + 1568]
    test rax, rax
    jz slow_196
    jmp rax
slow_196:
    mov eax, 196
    jmp mfplat_lazy_dispatch
mfproxy_MFRemovePeriodicCallback ENDP
PUBLIC mfproxy_MFScheduleWorkItem
mfproxy_MFScheduleWorkItem PROC
    mov rax, qword ptr [g_mfplat_procs + 1576]
    test rax, rax
    jz slow_197
    jmp rax
slow_197:
    mov eax, 197
    jmp mfplat_lazy_dispatch
mfproxy_MFScheduleWorkItem ENDP
PUBLIC mfproxy_MFScheduleWorkItemEx
mfproxy_MFScheduleWorkItemEx PROC
    mov rax, qword ptr [g_mfplat_procs + 1584]
    test rax, rax
    jz slow_198
    jmp rax
slow_198:
    mov eax, 198
    jmp mfplat_lazy_dispatch
mfproxy_MFScheduleWorkItemEx ENDP
PUBLIC mfproxy_MFSerializeAttributesToStream
mfproxy_MFSerializeAttributesToStream PROC
    mov rax, qword ptr [g_mfplat_procs + 1592]
    test rax, rax
    jz slow_199
    jmp rax
slow_199:
    mov eax, 199
    jmp mfplat_lazy_dispatch
mfproxy_MFSerializeAttributesToStream ENDP
PUBLIC mfproxy_MFSerializeEvent
mfproxy_MFSerializeEvent PROC
    mov rax, qword ptr [g_mfplat_procs + 1600]
    test rax, rax
    jz slow_200
    jmp rax
slow_200:
    mov eax, 200
    jmp mfplat_lazy_dispatch
mfproxy_MFSerializeEvent ENDP
PUBLIC mfproxy_MFSerializeMediaTypeToStream
mfproxy_MFSerializeMediaTypeToStream PROC
    mov rax, qword ptr [g_mfplat_procs + 1608]
    test rax, rax
    jz slow_201
    jmp rax
slow_201:
    mov eax, 201
    jmp mfplat_lazy_dispatch
mfproxy_MFSerializeMediaTypeToStream ENDP
PUBLIC mfproxy_MFSerializePresentationDescriptor
mfproxy_MFSerializePresentationDescriptor PROC
    mov rax, qword ptr [g_mfplat_procs + 1616]
    test rax, rax
    jz slow_202
    jmp rax
slow_202:
    mov eax, 202
    jmp mfplat_lazy_dispatch
mfproxy_MFSerializePresentationDescriptor ENDP
PUBLIC mfproxy_MFSetMinimumMemoryAlignment
mfproxy_MFSetMinimumMemoryAlignment PROC
    mov rax, qword ptr [g_mfplat_procs + 1624]
    test rax, rax
    jz slow_203
    jmp rax
slow_203:
    mov eax, 203
    jmp mfplat_lazy_dispatch
mfproxy_MFSetMinimumMemoryAlignment ENDP
PUBLIC mfproxy_MFSetSockaddrAny
mfproxy_MFSetSockaddrAny PROC
    mov rax, qword ptr [g_mfplat_procs + 1632]
    test rax, rax
    jz slow_204
    jmp rax
slow_204:
    mov eax, 204
    jmp mfplat_lazy_dispatch
mfproxy_MFSetSockaddrAny ENDP
PUBLIC mfproxy_MFSetWindowForContentProtection
mfproxy_MFSetWindowForContentProtection PROC
    mov rax, qword ptr [g_mfplat_procs + 1640]
    test rax, rax
    jz slow_205
    jmp rax
slow_205:
    mov eax, 205
    jmp mfplat_lazy_dispatch
mfproxy_MFSetWindowForContentProtection ENDP
PUBLIC mfproxy_MFShutdown
mfproxy_MFShutdown PROC
    mov rax, qword ptr [g_mfplat_procs + 1648]
    test rax, rax
    jz slow_206
    jmp rax
slow_206:
    mov eax, 206
    jmp mfplat_lazy_dispatch
mfproxy_MFShutdown ENDP
PUBLIC mfproxy_MFSplitSample
mfproxy_MFSplitSample PROC
    mov rax, qword ptr [g_mfplat_procs + 1656]
    test rax, rax
    jz slow_207
    jmp rax
slow_207:
    mov eax, 207
    jmp mfplat_lazy_dispatch
mfproxy_MFSplitSample ENDP
PUBLIC mfproxy_MFStartup
mfproxy_MFStartup PROC
    mov rax, qword ptr [g_mfplat_procs + 1664]
    test rax, rax
    jz slow_208
    jmp rax
slow_208:
    mov eax, 208
    jmp mfplat_lazy_dispatch
mfproxy_MFStartup ENDP
PUBLIC mfproxy_MFStreamDescriptorProtectMediaType
mfproxy_MFStreamDescriptorProtectMediaType PROC
    mov rax, qword ptr [g_mfplat_procs + 1672]
    test rax, rax
    jz slow_209
    jmp rax
slow_209:
    mov eax, 209
    jmp mfplat_lazy_dispatch
mfproxy_MFStreamDescriptorProtectMediaType ENDP
PUBLIC mfproxy_MFTEnum
mfproxy_MFTEnum PROC
    mov rax, qword ptr [g_mfplat_procs + 1680]
    test rax, rax
    jz slow_210
    jmp rax
slow_210:
    mov eax, 210
    jmp mfplat_lazy_dispatch
mfproxy_MFTEnum ENDP
PUBLIC mfproxy_MFTEnum2
mfproxy_MFTEnum2 PROC
    mov rax, qword ptr [g_mfplat_procs + 1688]
    test rax, rax
    jz slow_211
    jmp rax
slow_211:
    mov eax, 211
    jmp mfplat_lazy_dispatch
mfproxy_MFTEnum2 ENDP
PUBLIC mfproxy_MFTEnumEx
mfproxy_MFTEnumEx PROC
    mov rax, qword ptr [g_mfplat_procs + 1696]
    test rax, rax
    jz slow_212
    jmp rax
slow_212:
    mov eax, 212
    jmp mfplat_lazy_dispatch
mfproxy_MFTEnumEx ENDP
PUBLIC mfproxy_MFTGetInfo
mfproxy_MFTGetInfo PROC
    mov rax, qword ptr [g_mfplat_procs + 1704]
    test rax, rax
    jz slow_213
    jmp rax
slow_213:
    mov eax, 213
    jmp mfplat_lazy_dispatch
mfproxy_MFTGetInfo ENDP
PUBLIC mfproxy_MFTRegister
mfproxy_MFTRegister PROC
    mov rax, qword ptr [g_mfplat_procs + 1712]
    test rax, rax
    jz slow_214
    jmp rax
slow_214:
    mov eax, 214
    jmp mfplat_lazy_dispatch
mfproxy_MFTRegister ENDP
PUBLIC mfproxy_MFTRegisterLocal
mfproxy_MFTRegisterLocal PROC
    mov rax, qword ptr [g_mfplat_procs + 1720]
    test rax, rax
    jz slow_215
    jmp rax
slow_215:
    mov eax, 215
    jmp mfplat_lazy_dispatch
mfproxy_MFTRegisterLocal ENDP
PUBLIC mfproxy_MFTRegisterLocalByCLSID
mfproxy_MFTRegisterLocalByCLSID PROC
    mov rax, qword ptr [g_mfplat_procs + 1728]
    test rax, rax
    jz slow_216
    jmp rax
slow_216:
    mov eax, 216
    jmp mfplat_lazy_dispatch
mfproxy_MFTRegisterLocalByCLSID ENDP
PUBLIC mfproxy_MFTUnregister
mfproxy_MFTUnregister PROC
    mov rax, qword ptr [g_mfplat_procs + 1736]
    test rax, rax
    jz slow_217
    jmp rax
slow_217:
    mov eax, 217
    jmp mfplat_lazy_dispatch
mfproxy_MFTUnregister ENDP
PUBLIC mfproxy_MFTUnregisterLocal
mfproxy_MFTUnregisterLocal PROC
    mov rax, qword ptr [g_mfplat_procs + 1744]
    test rax, rax
    jz slow_218
    jmp rax
slow_218:
    mov eax, 218
    jmp mfplat_lazy_dispatch
mfproxy_MFTUnregisterLocal ENDP
PUBLIC mfproxy_MFTUnregisterLocalByCLSID
mfproxy_MFTUnregisterLocalByCLSID PROC
    mov rax, qword ptr [g_mfplat_procs + 1752]
    test rax, rax
    jz slow_219
    jmp rax
slow_219:
    mov eax, 219
    jmp mfplat_lazy_dispatch
mfproxy_MFTUnregisterLocalByCLSID ENDP
PUBLIC mfproxy_MFTraceError
mfproxy_MFTraceError PROC
    mov rax, qword ptr [g_mfplat_procs + 1760]
    test rax, rax
    jz slow_220
    jmp rax
slow_220:
    mov eax, 220
    jmp mfplat_lazy_dispatch
mfproxy_MFTraceError ENDP
PUBLIC mfproxy_MFTraceFuncEnter
mfproxy_MFTraceFuncEnter PROC
    mov rax, qword ptr [g_mfplat_procs + 1768]
    test rax, rax
    jz slow_221
    jmp rax
slow_221:
    mov eax, 221
    jmp mfplat_lazy_dispatch
mfproxy_MFTraceFuncEnter ENDP
PUBLIC mfproxy_MFUnjoinWorkQueue
mfproxy_MFUnjoinWorkQueue PROC
    mov rax, qword ptr [g_mfplat_procs + 1776]
    test rax, rax
    jz slow_222
    jmp rax
slow_222:
    mov eax, 222
    jmp mfplat_lazy_dispatch
mfproxy_MFUnjoinWorkQueue ENDP
PUBLIC mfproxy_MFUnlockDXGIDeviceManager
mfproxy_MFUnlockDXGIDeviceManager PROC
    mov rax, qword ptr [g_mfplat_procs + 1784]
    test rax, rax
    jz slow_223
    jmp rax
slow_223:
    mov eax, 223
    jmp mfplat_lazy_dispatch
mfproxy_MFUnlockDXGIDeviceManager ENDP
PUBLIC mfproxy_MFUnlockPlatform
mfproxy_MFUnlockPlatform PROC
    mov rax, qword ptr [g_mfplat_procs + 1792]
    test rax, rax
    jz slow_224
    jmp rax
slow_224:
    mov eax, 224
    jmp mfplat_lazy_dispatch
mfproxy_MFUnlockPlatform ENDP
PUBLIC mfproxy_MFUnlockWorkQueue
mfproxy_MFUnlockWorkQueue PROC
    mov rax, qword ptr [g_mfplat_procs + 1800]
    test rax, rax
    jz slow_225
    jmp rax
slow_225:
    mov eax, 225
    jmp mfplat_lazy_dispatch
mfproxy_MFUnlockWorkQueue ENDP
PUBLIC mfproxy_MFUnregisterPlatformFromMMCSS
mfproxy_MFUnregisterPlatformFromMMCSS PROC
    mov rax, qword ptr [g_mfplat_procs + 1808]
    test rax, rax
    jz slow_226
    jmp rax
slow_226:
    mov eax, 226
    jmp mfplat_lazy_dispatch
mfproxy_MFUnregisterPlatformFromMMCSS ENDP
PUBLIC mfproxy_MFUnwrapMediaType
mfproxy_MFUnwrapMediaType PROC
    mov rax, qword ptr [g_mfplat_procs + 1816]
    test rax, rax
    jz slow_227
    jmp rax
slow_227:
    mov eax, 227
    jmp mfplat_lazy_dispatch
mfproxy_MFUnwrapMediaType ENDP
PUBLIC mfproxy_MFValidateMediaTypeSize
mfproxy_MFValidateMediaTypeSize PROC
    mov rax, qword ptr [g_mfplat_procs + 1824]
    test rax, rax
    jz slow_228
    jmp rax
slow_228:
    mov eax, 228
    jmp mfplat_lazy_dispatch
mfproxy_MFValidateMediaTypeSize ENDP
PUBLIC mfproxy_MFWrapMediaType
mfproxy_MFWrapMediaType PROC
    mov rax, qword ptr [g_mfplat_procs + 1832]
    test rax, rax
    jz slow_229
    jmp rax
slow_229:
    mov eax, 229
    jmp mfplat_lazy_dispatch
mfproxy_MFWrapMediaType ENDP
PUBLIC mfproxy_MFWrapSocket
mfproxy_MFWrapSocket PROC
    mov rax, qword ptr [g_mfplat_procs + 1840]
    test rax, rax
    jz slow_230
    jmp rax
slow_230:
    mov eax, 230
    jmp mfplat_lazy_dispatch
mfproxy_MFWrapSocket ENDP
PUBLIC mfproxy_MFllMulDiv
mfproxy_MFllMulDiv PROC
    mov rax, qword ptr [g_mfplat_procs + 1848]
    test rax, rax
    jz slow_231
    jmp rax
slow_231:
    mov eax, 231
    jmp mfplat_lazy_dispatch
mfproxy_MFllMulDiv ENDP
PUBLIC mfproxy_PropVariantFromStream
mfproxy_PropVariantFromStream PROC
    mov rax, qword ptr [g_mfplat_procs + 1856]
    test rax, rax
    jz slow_232
    jmp rax
slow_232:
    mov eax, 232
    jmp mfplat_lazy_dispatch
mfproxy_PropVariantFromStream ENDP
PUBLIC mfproxy_PropVariantToStream
mfproxy_PropVariantToStream PROC
    mov rax, qword ptr [g_mfplat_procs + 1864]
    test rax, rax
    jz slow_233
    jmp rax
slow_233:
    mov eax, 233
    jmp mfplat_lazy_dispatch
mfproxy_PropVariantToStream ENDP
END
