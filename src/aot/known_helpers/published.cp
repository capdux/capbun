// Source: bun-v1.5.0 src/aot/known_helpers/published.rs | Eco: decouple

pub enum WrapperKind: u8 {
    CommonJs,
    Esm,
}

pub enum WrapperArgument: u8 {
    Exports,
    Module,
    Require,
    Other,
}

pub struct Wrapper {
    kind: WrapperKind = .CommonJs,
    takes_literal: bool = false,
    arguments: []const WrapperArgument = [],
}

pub enum Helper: u8 {
    ExportStar,
    ExportStarInLine,
    CreateBinding,
    ClassPrivateFieldGet,
    ClassPrivateFieldSet,
    ClassPrivateFieldIn,
    AssertClassBrand,
    CheckPrivateRedeclaration,
    PrivateElementAdd,
    PrivateGetterCall,
    PrivateSetterCall,
    ClassExtractFieldDescriptor,
    ClassApplyDescriptorGet,
    ClassApplyDescriptorSet,
    PrivateAccessCheck,
    PrivateWrapper,
    ThrowTypeError,
    MarkAsModule,
    Export,
    ExportSetter,
    ReturnValue,
    CommonJs,
    Esm,
    Require,
    CopyProperties,
    ToCommonJs,
    ToEsModule,
    ReExport,
    SetModuleDefault,
    ImportStar,
    WildcardCache,
    ImportDefault,
    DefineProperties,
    CreateClass,
    ToPropertyKey,
    ToPrimitive,
    Typeof,
    DefineNormalProperty,
    PublicField,
    PossibleConstructorReturn,
    AssertThisInitialized,
    CallSuper,
    ClassCallCheck,
    CreateSuper,
    GetPrototypeOf,
    IsNativeReflectConstruct,
    HasOwn,
    Assign,
}

pub union(enum) Reference {
    Holder: void,
    Helper: Helper,
    Global: []const ([]const u8),
}

pub struct NamedReference {
    name: []const u8,
    reference: Reference,
}

pub union(enum) Shape {
    ExportStarBindsNamesTheTargetLacks: void,
    ExportStarOfKeysIfMissing: void,
    ExportStarInlineIfMissing: void,
    ExportStarInline: void,
    ExportStarInlineIfUnlisted: void,
    ExportStarInLineDefinesGettersForNamesThatDiffer: void,
    ExportStarInlineIfDifferent: void,
    CreateBindingDefinesGetter: void,
    CreateBindingReusesDescriptor: void,
    CreateBindingCopiesValue: void,
    ClassPrivateFieldGetFromWeakMap: void,
    ClassPrivateFieldGetByKind: void,
    ClassPrivateFieldSetInWeakMap: void,
    ClassPrivateFieldSetByKind: void,
    ClassPrivateFieldInAsksStateOrComparesConstructor: void,
    ClassPrivateFieldInAsksState: void,
    ClassPrivateFieldGetOfBrandedReceiver: void,
    ClassPrivateFieldGetOrGetterCall: void,
    ClassPrivateFieldSetOfBrandedReceiver: void,
    ClassPrivateFieldSetOrSetterCall: void,
    ClassPrivateMethodOfReceiver: void,
    AssertClassBrandAnswersReceiverOrMember: void,
    CheckPrivateRedeclarationThrows: void,
    PrivateFieldAddSetsEntry: void,
    PrivateMethodAddAddsEntry: void,
    PrivateElementAddAnswersCollection: void,
    PrivateElementAddAnswersNothing: void,
    PrivateGetterCallOfBrandedReceiver: void,
    PrivateSetterCallOfBrandedReceiver: void,
    ClassPrivateFieldGetByDescriptor: void,
    ClassPrivateFieldSetByDescriptor: void,
    ClassExtractFieldDescriptorAnswersEntry: void,
    ClassApplyDescriptorGetAnswersValue: void,
    ClassApplyDescriptorSetStoresValue: void,
    PrivateAccessCheckThrows: void,
    PrivateWrapperOfAccessors: void,
    ThrowTypeErrorThrowsMessage: void,
    MarkAsModuleDefinesFlag: void,
    MarkAsModuleWithTag: void,
    ExportDefinesGetters: void,
    ExportGettersOfLiteral: void,
    ExportGettersIfMissing: void,
    ExportMarksModuleAndDefinesGetters: void,
    ExportDefinesGettersAndSettersOfTheLastName: void,
    ExportDefinesGettersAndBoundSetters: void,
    ExportDefinesConfigurableGetters: void,
    ExportSetterStoresBoundReturnValue: void,
    ReturnValueReturnsArgument: void,
    Wrapper: Wrapper,
    RequireFactoryPrefersRequire: void,
    CopyPropertiesDefinesGettersForOwnNamesTheTargetLacks: void,
    ToCommonJsCopiesOntoNewMarkedObject: void,
    ToEsModuleShowsUnmarkedValueAsDefault: void,
    ToEsModuleShowsValueWithoutDefaultAsDefault: void,
    ReExportCopiesAllButDefault: void,
    SetModuleDefaultDefinesValue: void,
    SetModuleDefaultStoresValue: void,
    ImportStarAnswersMarkedValueOrBindsItsEnumerableNames: void,
    ImportStarAnswersMarkedValueOrBindsItsOwnNames: void,
    ImportStarMarkedOrCopied: void,
    WildcardCacheReturnsMap: void,
    ImportDefaultAnswersMarkedValueOrWrapsIt: void,
    DefinePropertiesOfDescriptors: void,
    DefinePropertiesOfDescriptorsUnderConvertedKeys: void,
    CreateClassDefinesBothSides: void,
    CreateClassDefinesBothSidesAndLocksPrototype: void,
    CreateClassDefinesPrototype: void,
    CreateClassDefinesAndLocksPrototype: void,
    ToPropertyKeyAnswersSymbolOrText: void,
    ToPrimitiveAsksMethodOfObject: void,
    TypeofAnswersSymbolForSymbols: void,
    DefineNormalPropertyDefinesWhatIsThereAndStoresWhatIsNot: void,
    PublicFieldAnswersValue: void,
    PublicFieldAnswersWhatDefiningAnswers: void,
    PublicFieldReturnsObject: void,
    PublicFieldWithConvertedKey: void,
    PossibleConstructorReturnOrThis: void,
    PossibleConstructorReturnChecked: void,
    AssertThisInitializedReturnsThis: void,
    CallSuperConstructsParent: void,
    ClassCallCheckByInstanceOf: void,
    CreateSuperConstructsParent: void,
    GetPrototypeOfReplacesItself: void,
    IsNativeReflectConstructByTrial: void,
    HasOwnByObjectPrototype: void,
    AssignReplacesItself: void,

    fn replaces_itself(): bool {
        return switch (_) {
            .TypeofAnswersSymbolForSymbols, .AssignReplacesItself => true,
            else => false,
        };
    }

    fn helper(): Helper {
        return switch (_) {
            .ExportStarBindsNamesTheTargetLacks => .ExportStar,
            .ExportStarOfKeysIfMissing => .ExportStar,
            .ExportStarInlineIfMissing => .ExportStarInLine,
            .ExportStarInline => .ExportStarInLine,
            .ExportStarInlineIfUnlisted => .ExportStarInLine,
            .ExportStarInLineDefinesGettersForNamesThatDiffer => .ExportStarInLine,
            .ExportStarInlineIfDifferent => .ExportStarInLine,
            .CreateBindingDefinesGetter => .CreateBinding,
            .CreateBindingReusesDescriptor => .CreateBinding,
            .CreateBindingCopiesValue => .CreateBinding,
            .ClassPrivateFieldGetFromWeakMap => .ClassPrivateFieldGet,
            .ClassPrivateFieldGetByKind => .ClassPrivateFieldGet,
            .ClassPrivateFieldSetInWeakMap => .ClassPrivateFieldSet,
            .ClassPrivateFieldSetByKind => .ClassPrivateFieldSet,
            .ClassPrivateFieldInAsksStateOrComparesConstructor => .ClassPrivateFieldIn,
            .ClassPrivateFieldInAsksState => .ClassPrivateFieldIn,
            .ClassPrivateFieldGetOfBrandedReceiver => .ClassPrivateFieldGet,
            .ClassPrivateFieldGetOrGetterCall => .ClassPrivateFieldGet,
            .ClassPrivateFieldSetOfBrandedReceiver => .ClassPrivateFieldSet,
            .ClassPrivateFieldSetOrSetterCall => .ClassPrivateFieldSet,
            .ClassPrivateMethodOfReceiver => .ClassPrivateFieldGet,
            .AssertClassBrandAnswersReceiverOrMember => .AssertClassBrand,
            .CheckPrivateRedeclarationThrows => .CheckPrivateRedeclaration,
            .PrivateFieldAddSetsEntry => .PrivateElementAdd,
            .PrivateMethodAddAddsEntry => .PrivateElementAdd,
            .PrivateElementAddAnswersCollection => .PrivateElementAdd,
            .PrivateElementAddAnswersNothing => .PrivateElementAdd,
            .PrivateGetterCallOfBrandedReceiver => .PrivateGetterCall,
            .PrivateSetterCallOfBrandedReceiver => .PrivateSetterCall,
            .ClassPrivateFieldGetByDescriptor => .ClassPrivateFieldGet,
            .ClassPrivateFieldSetByDescriptor => .ClassPrivateFieldSet,
            .ClassExtractFieldDescriptorAnswersEntry => .ClassExtractFieldDescriptor,
            .ClassApplyDescriptorGetAnswersValue => .ClassApplyDescriptorGet,
            .ClassApplyDescriptorSetStoresValue => .ClassApplyDescriptorSet,
            .PrivateAccessCheckThrows => .PrivateAccessCheck,
            .PrivateWrapperOfAccessors => .PrivateWrapper,
            .ThrowTypeErrorThrowsMessage => .ThrowTypeError,
            .MarkAsModuleDefinesFlag => .MarkAsModule,
            .MarkAsModuleWithTag => .MarkAsModule,
            .ExportDefinesGetters => .Export,
            .ExportGettersOfLiteral => .Export,
            .ExportGettersIfMissing => .Export,
            .ExportMarksModuleAndDefinesGetters => .Export,
            .ExportDefinesGettersAndSettersOfTheLastName => .Export,
            .ExportDefinesGettersAndBoundSetters => .Export,
            .ExportDefinesConfigurableGetters => .Export,
            .ExportSetterStoresBoundReturnValue => .ExportSetter,
            .ReturnValueReturnsArgument => .ReturnValue,
            .Wrapper w => switch (w.kind) {
                .CommonJs => .CommonJs,
                .Esm => .Esm,
            },
            .RequireFactoryPrefersRequire => .Require,
            .CopyPropertiesDefinesGettersForOwnNamesTheTargetLacks => .CopyProperties,
            .ToCommonJsCopiesOntoNewMarkedObject => .ToCommonJs,
            .ToEsModuleShowsUnmarkedValueAsDefault => .ToEsModule,
            .ToEsModuleShowsValueWithoutDefaultAsDefault => .ToEsModule,
            .ReExportCopiesAllButDefault => .ReExport,
            .SetModuleDefaultDefinesValue => .SetModuleDefault,
            .SetModuleDefaultStoresValue => .SetModuleDefault,
            .ImportStarAnswersMarkedValueOrBindsItsEnumerableNames => .ImportStar,
            .ImportStarAnswersMarkedValueOrBindsItsOwnNames => .ImportStar,
            .ImportStarMarkedOrCopied => .ImportStar,
            .WildcardCacheReturnsMap => .WildcardCache,
            .ImportDefaultAnswersMarkedValueOrWrapsIt => .ImportDefault,
            .DefinePropertiesOfDescriptors => .DefineProperties,
            .DefinePropertiesOfDescriptorsUnderConvertedKeys => .DefineProperties,
            .CreateClassDefinesBothSides => .CreateClass,
            .CreateClassDefinesBothSidesAndLocksPrototype => .CreateClass,
            .CreateClassDefinesPrototype => .CreateClass,
            .CreateClassDefinesAndLocksPrototype => .CreateClass,
            .ToPropertyKeyAnswersSymbolOrText => .ToPropertyKey,
            .ToPrimitiveAsksMethodOfObject => .ToPrimitive,
            .TypeofAnswersSymbolForSymbols => .Typeof,
            .DefineNormalPropertyDefinesWhatIsThereAndStoresWhatIsNot => .DefineNormalProperty,
            .PublicFieldAnswersValue => .PublicField,
            .PublicFieldAnswersWhatDefiningAnswers => .PublicField,
            .PublicFieldReturnsObject => .PublicField,
            .PublicFieldWithConvertedKey => .PublicField,
            .PossibleConstructorReturnOrThis => .PossibleConstructorReturn,
            .PossibleConstructorReturnChecked => .PossibleConstructorReturn,
            .AssertThisInitializedReturnsThis => .AssertThisInitialized,
            .CallSuperConstructsParent => .CallSuper,
            .ClassCallCheckByInstanceOf => .ClassCallCheck,
            .CreateSuperConstructsParent => .CreateSuper,
            .GetPrototypeOfReplacesItself => .GetPrototypeOf,
            .IsNativeReflectConstructByTrial => .IsNativeReflectConstruct,
            .HasOwnByObjectPrototype => .HasOwn,
            .AssignReplacesItself => .Assign,
        };
    }
}

pub struct PublishedFunction {
    signature: [4]u8,
    shape: Shape,
    text: []const u8,
    references: []const NamedReference,
    origin: []const u8,
}

const PATH_OBJECT_GETOWNPROPERTYNAMES: [2]([]const u8) = [ "Object", "getOwnPropertyNames" ];
const PATH_OBJECT_DEFINEPROPERTY: [2]([]const u8) = [ "Object", "defineProperty" ];
const PATH_OBJECT_GETOWNPROPERTYDESCRIPTOR: [2]([]const u8) = [ "Object", "getOwnPropertyDescriptor" ];
const PATH_OBJECT_PROTOTYPE_HASOWNPROPERTY: [3]([]const u8) = [ "Object", "prototype", "hasOwnProperty" ];
const PATH_OBJECT_CREATE: [2]([]const u8) = [ "Object", "create" ];
const PATH_OBJECT_GETPROTOTYPEOF: [2]([]const u8) = [ "Object", "getPrototypeOf" ];

const GET_OWN_PROPERTY_NAMES: NamedReference = NamedReference{ name: "__getOwnPropNames", reference: Reference{ .Global = PATH_OBJECT_GETOWNPROPERTYNAMES[0..] } };
const DEFINE_PROPERTY: NamedReference = NamedReference{ name: "__defProp", reference: Reference{ .Global = PATH_OBJECT_DEFINEPROPERTY[0..] } };
const GET_OWN_PROPERTY_DESCRIPTOR: NamedReference = NamedReference{ name: "__getOwnPropDesc", reference: Reference{ .Global = PATH_OBJECT_GETOWNPROPERTYDESCRIPTOR[0..] } };
const HAS_OWN_PROPERTY: NamedReference = NamedReference{ name: "__hasOwnProp", reference: Reference{ .Global = PATH_OBJECT_PROTOTYPE_HASOWNPROPERTY[0..] } };
const CREATE: NamedReference = NamedReference{ name: "__create", reference: Reference{ .Global = PATH_OBJECT_CREATE[0..] } };
const GET_PROTOTYPE_OF: NamedReference = NamedReference{ name: "__getProtoOf", reference: Reference{ .Global = PATH_OBJECT_GETPROTOTYPEOF[0..] } };
const COPY_PROPERTIES: NamedReference = NamedReference{ name: "__copyProps", reference: Reference{ .Helper = .CopyProperties } };
const WILDCARD_CACHE: NamedReference = NamedReference{ name: "_getRequireWildcardCache", reference: Reference{ .Helper = .WildcardCache } };
const DEFINE_NORMAL_PROPERTY: NamedReference = NamedReference{ name: "__defNormalProp", reference: Reference{ .Helper = .DefineNormalProperty } };
const ASSERT_CLASS_BRAND: NamedReference = NamedReference{ name: "_assertClassBrand", reference: Reference{ .Helper = .AssertClassBrand } };
const CHECK_PRIVATE_REDECLARATION: NamedReference = NamedReference{ name: "_checkPrivateRedeclaration", reference: Reference{ .Helper = .CheckPrivateRedeclaration } };
const ACCESS_CHECK: NamedReference = NamedReference{ name: "__accessCheck", reference: Reference{ .Helper = .PrivateAccessCheck } };
const EXTRACT_FIELD_DESCRIPTOR: NamedReference = NamedReference{ name: "_classExtractFieldDescriptor", reference: Reference{ .Helper = .ClassExtractFieldDescriptor } };
const APPLY_DESCRIPTOR_GET: NamedReference = NamedReference{ name: "_classApplyDescriptorGet", reference: Reference{ .Helper = .ClassApplyDescriptorGet } };
const APPLY_DESCRIPTOR_SET: NamedReference = NamedReference{ name: "_classApplyDescriptorSet", reference: Reference{ .Helper = .ClassApplyDescriptorSet } };
const PRIVATE_GET: NamedReference = NamedReference{ name: "__privateGet", reference: Reference{ .Helper = .ClassPrivateFieldGet } };
const PRIVATE_SET: NamedReference = NamedReference{ name: "__privateSet", reference: Reference{ .Helper = .ClassPrivateFieldSet } };
const TYPE_ERROR: NamedReference = NamedReference{ name: "__typeError", reference: Reference{ .Helper = .ThrowTypeError } };

const REFS_2: [1]NamedReference = [ CHECK_PRIVATE_REDECLARATION ];
const REFS_3: [1]NamedReference = [ CHECK_PRIVATE_REDECLARATION ];
const REFS_4: [1]NamedReference = [ ASSERT_CLASS_BRAND ];
const REFS_5: [1]NamedReference = [ ASSERT_CLASS_BRAND ];
const REFS_6: [1]NamedReference = [ ASSERT_CLASS_BRAND ];
const REFS_7: [1]NamedReference = [ ASSERT_CLASS_BRAND ];
const REFS_8: [1]NamedReference = [ ASSERT_CLASS_BRAND ];
const REFS_9: [1]NamedReference = [ ASSERT_CLASS_BRAND ];
const REFS_10: [2]NamedReference = [ EXTRACT_FIELD_DESCRIPTOR, APPLY_DESCRIPTOR_GET ];
const REFS_11: [2]NamedReference = [ EXTRACT_FIELD_DESCRIPTOR, APPLY_DESCRIPTOR_SET ];
const REFS_16: [2]NamedReference = [ PRIVATE_SET, PRIVATE_GET ];
const REFS_18: [1]NamedReference = [ TYPE_ERROR ];
const REFS_20: [1]NamedReference = [ TYPE_ERROR ];
const REFS_22: [1]NamedReference = [ ACCESS_CHECK ];
const REFS_23: [1]NamedReference = [ ACCESS_CHECK ];
const REFS_24: [1]NamedReference = [ TYPE_ERROR ];
const REFS_26: [1]NamedReference = [ ACCESS_CHECK ];
const REFS_27: [1]NamedReference = [ ACCESS_CHECK ];
const REFS_28: [1]NamedReference = [ ACCESS_CHECK ];
const REFS_29: [1]NamedReference = [ ACCESS_CHECK ];
const REFS_30: [1]NamedReference = [ DEFINE_PROPERTY ];
const REFS_31: [1]NamedReference = [ DEFINE_NORMAL_PROPERTY ];
const REFS_32: [1]NamedReference = [ DEFINE_NORMAL_PROPERTY ];
const REFS_34: [1]NamedReference = [ NamedReference{ name: "_toPropertyKey", reference: Reference{ .Helper = .ToPropertyKey } } ];
const REFS_35: [1]NamedReference = [ NamedReference{ name: "_toPropertyKey", reference: Reference{ .Helper = .ToPropertyKey } } ];
const REFS_37: [1]NamedReference = [ NamedReference{ name: "_assertThisInitialized", reference: Reference{ .Helper = .AssertThisInitialized } } ];
const REFS_38: [1]NamedReference = [ NamedReference{ name: "_assertThisInitialized", reference: Reference{ .Helper = .AssertThisInitialized } } ];
const REFS_39: [1]NamedReference = [ NamedReference{ name: "_assertThisInitialized", reference: Reference{ .Helper = .AssertThisInitialized } } ];
const REFS_40: [1]NamedReference = [ NamedReference{ name: "_typeof", reference: Reference{ .Helper = .Typeof } } ];
const REFS_41: [2]NamedReference = [ NamedReference{ name: "_typeof", reference: Reference{ .Helper = .Typeof } }, NamedReference{ name: "_assertThisInitialized", reference: Reference{ .Helper = .AssertThisInitialized } } ];
const REFS_42: [2]NamedReference = [ NamedReference{ name: "_typeof", reference: Reference{ .Helper = .Typeof } }, NamedReference{ name: "_assertThisInitialized", reference: Reference{ .Helper = .AssertThisInitialized } } ];
const REFS_43: [2]NamedReference = [ NamedReference{ name: "_typeof", reference: Reference{ .Helper = .Typeof } }, NamedReference{ name: "_assertThisInitialized", reference: Reference{ .Helper = .AssertThisInitialized } } ];
const REFS_45: [3]NamedReference = [ NamedReference{ name: "_getPrototypeOf", reference: Reference{ .Helper = .GetPrototypeOf } }, NamedReference{ name: "_possibleConstructorReturn", reference: Reference{ .Helper = .PossibleConstructorReturn } }, NamedReference{ name: "_isNativeReflectConstruct", reference: Reference{ .Helper = .IsNativeReflectConstruct } } ];
const REFS_46: [3]NamedReference = [ NamedReference{ name: "_getPrototypeOf", reference: Reference{ .Helper = .GetPrototypeOf } }, NamedReference{ name: "_possibleConstructorReturn", reference: Reference{ .Helper = .PossibleConstructorReturn } }, NamedReference{ name: "_isNativeReflectConstruct", reference: Reference{ .Helper = .IsNativeReflectConstruct } } ];
const REFS_47: [3]NamedReference = [ NamedReference{ name: "_isNativeReflectConstruct", reference: Reference{ .Helper = .IsNativeReflectConstruct } }, NamedReference{ name: "_getPrototypeOf", reference: Reference{ .Helper = .GetPrototypeOf } }, NamedReference{ name: "_possibleConstructorReturn", reference: Reference{ .Helper = .PossibleConstructorReturn } } ];
const REFS_56: [1]NamedReference = [ NamedReference{ name: "_defineProperties", reference: Reference{ .Helper = .DefineProperties } } ];
const REFS_57: [1]NamedReference = [ NamedReference{ name: "_defineProperties", reference: Reference{ .Helper = .DefineProperties } } ];
const REFS_58: [1]NamedReference = [ NamedReference{ name: "_toPropertyKey", reference: Reference{ .Helper = .ToPropertyKey } } ];
const REFS_59: [1]NamedReference = [ NamedReference{ name: "_toPropertyKey", reference: Reference{ .Helper = .ToPropertyKey } } ];
const REFS_60: [1]NamedReference = [ NamedReference{ name: "_defineProperties", reference: Reference{ .Helper = .DefineProperties } } ];
const REFS_61: [1]NamedReference = [ NamedReference{ name: "_defineProperties", reference: Reference{ .Helper = .DefineProperties } } ];
const REFS_62: [1]NamedReference = [ NamedReference{ name: "_defineProperties", reference: Reference{ .Helper = .DefineProperties } } ];
const REFS_63: [1]NamedReference = [ NamedReference{ name: "_defineProperties", reference: Reference{ .Helper = .DefineProperties } } ];
const REFS_64: [1]NamedReference = [ NamedReference{ name: "_defineProperties", reference: Reference{ .Helper = .DefineProperties } } ];
const REFS_65: [1]NamedReference = [ NamedReference{ name: "_defineProperties", reference: Reference{ .Helper = .DefineProperties } } ];
const REFS_66: [1]NamedReference = [ NamedReference{ name: "_defineProperties", reference: Reference{ .Helper = .DefineProperties } } ];
const REFS_67: [2]NamedReference = [ NamedReference{ name: "_toPrimitive", reference: Reference{ .Helper = .ToPrimitive } }, NamedReference{ name: "_typeof", reference: Reference{ .Helper = .Typeof } } ];
const REFS_68: [2]NamedReference = [ NamedReference{ name: "_toPrimitive", reference: Reference{ .Helper = .ToPrimitive } }, NamedReference{ name: "_typeof", reference: Reference{ .Helper = .Typeof } } ];
const REFS_69: [2]NamedReference = [ NamedReference{ name: "_toPrimitive", reference: Reference{ .Helper = .ToPrimitive } }, NamedReference{ name: "_typeof", reference: Reference{ .Helper = .Typeof } } ];
const REFS_70: [1]NamedReference = [ NamedReference{ name: "_typeof", reference: Reference{ .Helper = .Typeof } } ];
const REFS_71: [1]NamedReference = [ NamedReference{ name: "_typeof", reference: Reference{ .Helper = .Typeof } } ];
const REFS_72: [1]NamedReference = [ NamedReference{ name: "_toPrimitive", reference: Reference{ .Helper = .ToPrimitive } } ];
const REFS_73: [1]NamedReference = [ NamedReference{ name: "_toPrimitive", reference: Reference{ .Helper = .ToPrimitive } } ];
const REFS_77: [1]NamedReference = [ NamedReference{ name: "_typeof", reference: Reference{ .Helper = .Typeof } } ];
const REFS_79: [1]NamedReference = [ NamedReference{ name: "_typeof", reference: Reference{ .Helper = .Typeof } } ];
const REFS_80: [1]NamedReference = [ NamedReference{ name: "_typeof", reference: Reference{ .Helper = .Typeof } } ];
const REFS_87: [1]NamedReference = [ NamedReference{ name: "__createBinding", reference: Reference{ .Helper = .CreateBinding } } ];
const REFS_88: [1]NamedReference = [ NamedReference{ name: "_x", reference: .Holder } ];
const REFS_89: [2]NamedReference = [ NamedReference{ name: "_exportNames", reference: .Holder }, NamedReference{ name: "_x", reference: .Holder } ];
const REFS_90: [1]NamedReference = [ NamedReference{ name: "_x", reference: .Holder } ];
const REFS_91: [2]NamedReference = [ NamedReference{ name: "_exportNames", reference: .Holder }, NamedReference{ name: "_x", reference: .Holder } ];
const REFS_92: [1]NamedReference = [ NamedReference{ name: "_x", reference: .Holder } ];
const REFS_93: [1]NamedReference = [ NamedReference{ name: "_x", reference: .Holder } ];
const REFS_94: [2]NamedReference = [ NamedReference{ name: "_exportNames", reference: .Holder }, NamedReference{ name: "_x", reference: .Holder } ];
const REFS_95: [2]NamedReference = [ NamedReference{ name: "_exportNames", reference: .Holder }, NamedReference{ name: "_x", reference: .Holder } ];
const REFS_96: [1]NamedReference = [ NamedReference{ name: "_x", reference: .Holder } ];
const REFS_106: [1]NamedReference = [ DEFINE_PROPERTY ];
const REFS_107: [1]NamedReference = [ DEFINE_PROPERTY ];
const REFS_110: [1]NamedReference = [ NamedReference{ name: "__webpack_require__", reference: .Holder } ];
const REFS_111: [1]NamedReference = [ NamedReference{ name: "n", reference: .Holder } ];
const REFS_115: [2]NamedReference = [ NamedReference{ name: "__markAsModule", reference: Reference{ .Helper = .MarkAsModule } }, DEFINE_PROPERTY ];
const REFS_116: [1]NamedReference = [ DEFINE_PROPERTY ];
const REFS_117: [2]NamedReference = [ DEFINE_PROPERTY, NamedReference{ name: "__exportSetter", reference: Reference{ .Helper = .ExportSetter } } ];
const REFS_118: [1]NamedReference = [ DEFINE_PROPERTY ];
const REFS_119: [1]NamedReference = [ NamedReference{ name: "__returnValue", reference: Reference{ .Helper = .ReturnValue } } ];
const REFS_123: [4]NamedReference = [ GET_OWN_PROPERTY_NAMES, HAS_OWN_PROPERTY, DEFINE_PROPERTY, GET_OWN_PROPERTY_DESCRIPTOR ];
const REFS_124: [4]NamedReference = [ GET_OWN_PROPERTY_NAMES, HAS_OWN_PROPERTY, DEFINE_PROPERTY, GET_OWN_PROPERTY_DESCRIPTOR ];
const REFS_125: [4]NamedReference = [ GET_OWN_PROPERTY_NAMES, HAS_OWN_PROPERTY, DEFINE_PROPERTY, GET_OWN_PROPERTY_DESCRIPTOR ];
const REFS_126: [2]NamedReference = [ COPY_PROPERTIES, DEFINE_PROPERTY ];
const REFS_127: [4]NamedReference = [ CREATE, GET_PROTOTYPE_OF, COPY_PROPERTIES, DEFINE_PROPERTY ];
const REFS_128: [5]NamedReference = [ CREATE, GET_PROTOTYPE_OF, COPY_PROPERTIES, HAS_OWN_PROPERTY, DEFINE_PROPERTY ];
const REFS_129: [1]NamedReference = [ COPY_PROPERTIES ];
const REFS_132: [2]NamedReference = [ NamedReference{ name: "__createBinding", reference: Reference{ .Helper = .CreateBinding } }, NamedReference{ name: "__setModuleDefault", reference: Reference{ .Helper = .SetModuleDefault } } ];
const REFS_133: [2]NamedReference = [ NamedReference{ name: "__createBinding", reference: Reference{ .Helper = .CreateBinding } }, NamedReference{ name: "__setModuleDefault", reference: Reference{ .Helper = .SetModuleDefault } } ];
const REFS_139: [1]NamedReference = [ WILDCARD_CACHE ];
const REFS_140: [1]NamedReference = [ WILDCARD_CACHE ];
const REFS_141: [1]NamedReference = [ WILDCARD_CACHE ];
const REFS_142: [1]NamedReference = [ WILDCARD_CACHE ];
const REFS_145: [2]NamedReference = [ NamedReference{ name: "_typeof", reference: Reference{ .Helper = .Typeof } }, WILDCARD_CACHE ];

const EMPTY_REFS: [0]NamedReference = undefined;

pub const PUBLISHED_FUNCTIONS: [147]PublishedFunction = [
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .AssertClassBrandAnswersReceiverOrMember,
        text: "function(e, t, n) {\nif (\"function\" == typeof e ? e === t : e.has(t)) return arguments.length < 3 ? t : n;\nthrow new TypeError(\"Private element is not present on this object\");\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.24.0 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 0), @as(u8, 4) ],
        shape: .CheckPrivateRedeclarationThrows,
        text: "function(e, t) {\nif (t.has(e)) throw new TypeError(\"Cannot initialize the same private elements twice on an object\");\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.14 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 2), @as(u8, 0), @as(u8, 1) ],
        shape: .PrivateFieldAddSetsEntry,
        text: "function(e, t, a) {\n_checkPrivateRedeclaration(e, t), t.set(e, a);\n}",
        references: REFS_2[0..],
        origin: "babel 7.14 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 2), @as(u8, 0), @as(u8, 1) ],
        shape: .PrivateMethodAddAddsEntry,
        text: "function(e, a) {\n_checkPrivateRedeclaration(e, a), a.add(e);\n}",
        references: REFS_3[0..],
        origin: "babel 7.14 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 0), @as(u8, 3) ],
        shape: .ClassPrivateFieldGetOfBrandedReceiver,
        text: "function(s, a) {\nreturn s.get(_assertClassBrand(s, a));\n}",
        references: REFS_4[0..],
        origin: "babel 7.24 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 1), @as(u8, 0), @as(u8, 3) ],
        shape: .ClassPrivateFieldSetOfBrandedReceiver,
        text: "function(s, a, r) {\nreturn s.set(_assertClassBrand(s, a), r), r;\n}",
        references: REFS_5[0..],
        origin: "babel 7.24.6 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 2), @as(u8, 0), @as(u8, 1) ],
        shape: .ClassPrivateFieldSetOfBrandedReceiver,
        text: "function(privateMap, receiver, value) {\nprivateMap.set(_assertClassBrand(privateMap, receiver), value);\nreturn value;\n}",
        references: REFS_6[0..],
        origin: "babel 7.24.0 to 7.24.5",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 1), @as(u8, 0), @as(u8, 3) ],
        shape: .PrivateGetterCallOfBrandedReceiver,
        text: "function(s, r, a) {\nreturn a(_assertClassBrand(s, r));\n}",
        references: REFS_7[0..],
        origin: "babel 7.24 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 4), @as(u8, 1), @as(u8, 0), @as(u8, 3) ],
        shape: .PrivateSetterCallOfBrandedReceiver,
        text: "function(s, r, a, t) {\nreturn r(_assertClassBrand(s, a), t), t;\n}",
        references: REFS_8[0..],
        origin: "babel 7.24.6 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 4), @as(u8, 2), @as(u8, 0), @as(u8, 1) ],
        shape: .PrivateSetterCallOfBrandedReceiver,
        text: "function(privateMap, setter, receiver, value) {\nsetter(_assertClassBrand(privateMap, receiver), value);\nreturn value;\n}",
        references: REFS_9[0..],
        origin: "babel 7.24.0 to 7.24.5",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 2), @as(u8, 0), @as(u8, 2) ],
        shape: .ClassPrivateFieldGetByDescriptor,
        text: "function(receiver, privateMap) {\nvar descriptor = _classExtractFieldDescriptor(receiver, privateMap, \"get\");\nreturn _classApplyDescriptorGet(receiver, descriptor);\n}",
        references: REFS_10[0..],
        origin: "babel 7.14 to 7.23, swc",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 3), @as(u8, 0), @as(u8, 2) ],
        shape: .ClassPrivateFieldSetByDescriptor,
        text: "function(receiver, privateMap, value) {\nvar descriptor = _classExtractFieldDescriptor(receiver, privateMap, \"set\");\n_classApplyDescriptorSet(receiver, descriptor, value);\nreturn value;\n}",
        references: REFS_11[0..],
        origin: "babel 7.14 to 7.23, swc",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .ClassExtractFieldDescriptorAnswersEntry,
        text: "function(receiver, privateMap, action) {\nif (!privateMap.has(receiver)) {\nthrow new TypeError(\"attempted to \" + action + \" private field on non-instance\");\n}\nreturn privateMap.get(receiver);\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.14 to 7.23, swc",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .ClassApplyDescriptorGetAnswersValue,
        text: "function(receiver, descriptor) {\nif (descriptor.get) {\nreturn descriptor.get.call(receiver);\n}\nreturn descriptor.value;\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.14 to 7.23, swc",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 1), @as(u8, 0), @as(u8, 4) ],
        shape: .ClassApplyDescriptorSetStoresValue,
        text: "function(receiver, descriptor, value) {\nif (descriptor.set) {\ndescriptor.set.call(receiver, value);\n} else {\nif (!descriptor.writable) {\nthrow new TypeError(\"attempted to set read only private field\");\n}\ndescriptor.value = value;\n}\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.14 to 7.23, swc",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .ClassPrivateMethodOfReceiver,
        text: "function(receiver, privateSet, fn) {\nif (!privateSet.has(receiver)) {\nthrow new TypeError(\"attempted to get private field on non-instance\");\n}\nreturn fn;\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.0 to 7.23, swc",
    },
    PublishedFunction{
        signature: [ @as(u8, 4), @as(u8, 255), @as(u8, 1), @as(u8, 6) ],
        shape: .PrivateWrapperOfAccessors,
        text: "(obj, member, setter, getter) => ({\nset _(value) {\n__privateSet(obj, member, value, setter);\n},\nget _() {\nreturn __privateGet(obj, member, getter);\n}\n})",
        references: REFS_16[0..],
        origin: "esbuild 0.11 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 1), @as(u8, 1), @as(u8, 12) ],
        shape: .ThrowTypeErrorThrowsMessage,
        text: "(msg) => {\nthrow TypeError(msg);\n}",
        references: EMPTY_REFS[0..0],
        origin: "esbuild 0.21 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 255), @as(u8, 1), @as(u8, 4) ],
        shape: .PrivateAccessCheckThrows,
        text: "(obj, member, msg) => member.has(obj) || __typeError(\"Cannot \" + msg)",
        references: REFS_18[0..],
        origin: "esbuild 0.21 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 1), @as(u8, 1), @as(u8, 4) ],
        shape: .PrivateAccessCheckThrows,
        text: "(obj, member, msg) => {\nif (!member.has(obj)) throw TypeError(\"Cannot \" + msg);\n}",
        references: EMPTY_REFS[0..0],
        origin: "esbuild 0.11 to 0.20",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 255), @as(u8, 1), @as(u8, 3) ],
        shape: .ClassPrivateFieldInAsksState,
        text: "(member, obj) => Object(obj) !== obj ? __typeError('Cannot use the \"in\" operator on this value') : member.has(obj)",
        references: REFS_20[0..],
        origin: "esbuild 0.21 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 2), @as(u8, 1), @as(u8, 4) ],
        shape: .ClassPrivateFieldInAsksState,
        text: "(member, obj) => {\nif (Object(obj) !== obj) throw TypeError('Cannot use the \"in\" operator on this value');\nreturn member.has(obj);\n}",
        references: EMPTY_REFS[0..0],
        origin: "esbuild 0.11 to 0.20",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 255), @as(u8, 1), @as(u8, 4) ],
        shape: .ClassPrivateFieldGetOrGetterCall,
        text: "(obj, member, getter) => (__accessCheck(obj, member, \"read from private field\"), getter ? getter.call(obj) : member.get(obj))",
        references: REFS_22[0..],
        origin: "esbuild 0.21 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 2), @as(u8, 1), @as(u8, 1) ],
        shape: .ClassPrivateFieldGetOrGetterCall,
        text: "(obj, member, getter) => {\n__accessCheck(obj, member, \"read from private field\");\nreturn getter ? getter.call(obj) : member.get(obj);\n}",
        references: REFS_23[0..],
        origin: "esbuild 0.11 to 0.20",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 255), @as(u8, 1), @as(u8, 3) ],
        shape: .PrivateElementAddAnswersCollection,
        text: "(obj, member, value) => member.has(obj) ? __typeError(\"Cannot add the same private member more than once\") : member instanceof WeakSet ? member.add(obj) : member.set(obj, value)",
        references: REFS_24[0..],
        origin: "esbuild 0.21 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 2), @as(u8, 1), @as(u8, 4) ],
        shape: .PrivateElementAddAnswersNothing,
        text: "(obj, member, value) => {\nif (member.has(obj)) throw TypeError(\"Cannot add the same private member more than once\");\nmember instanceof WeakSet ? member.add(obj) : member.set(obj, value);\n}",
        references: EMPTY_REFS[0..0],
        origin: "esbuild 0.11 to 0.20",
    },
    PublishedFunction{
        signature: [ @as(u8, 4), @as(u8, 255), @as(u8, 1), @as(u8, 4) ],
        shape: .ClassPrivateFieldSetOrSetterCall,
        text: "(obj, member, value, setter) => (__accessCheck(obj, member, \"write to private field\"), setter ? setter.call(obj, value) : member.set(obj, value), value)",
        references: REFS_26[0..],
        origin: "esbuild 0.21 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 4), @as(u8, 3), @as(u8, 1), @as(u8, 1) ],
        shape: .ClassPrivateFieldSetOrSetterCall,
        text: "(obj, member, value, setter) => {\n__accessCheck(obj, member, \"write to private field\");\nsetter ? setter.call(obj, value) : member.set(obj, value);\nreturn value;\n}",
        references: REFS_27[0..],
        origin: "esbuild 0.11 to 0.20",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 255), @as(u8, 1), @as(u8, 4) ],
        shape: .ClassPrivateMethodOfReceiver,
        text: "(obj, member, method) => (__accessCheck(obj, member, \"access private method\"), method)",
        references: REFS_28[0..],
        origin: "esbuild 0.21 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 2), @as(u8, 1), @as(u8, 1) ],
        shape: .ClassPrivateMethodOfReceiver,
        text: "(obj, member, method) => {\n__accessCheck(obj, member, \"access private method\");\nreturn method;\n}",
        references: REFS_29[0..],
        origin: "esbuild 0.11 to 0.20",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 255), @as(u8, 1), @as(u8, 3) ],
        shape: .DefineNormalPropertyDefinesWhatIsThereAndStoresWhatIsNot,
        text: "(obj, key, value) => key in obj ? __defProp(obj, key, { enumerable: true, configurable: true, writable: true, value }) : obj[key] = value",
        references: REFS_30[0..],
        origin: "esbuild 0.11 and after; bun",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 2), @as(u8, 1), @as(u8, 1) ],
        shape: .PublicFieldAnswersValue,
        text: "(obj, key, value) => {\n__defNormalProp(obj, typeof key !== \"symbol\" ? key + \"\" : key, value);\nreturn value;\n}",
        references: REFS_31[0..],
        origin: "esbuild 0.11 to 0.20",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 255), @as(u8, 1), @as(u8, 1) ],
        shape: .PublicFieldAnswersWhatDefiningAnswers,
        text: "(obj, key, value) => __defNormalProp(obj, typeof key !== \"symbol\" ? key + \"\" : key, value)",
        references: REFS_32[0..],
        origin: "esbuild 0.21 and after; bun",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .PublicFieldReturnsObject,
        text: "function(obj, key, value) {\nif (key in obj) {\nObject.defineProperty(obj, key, { value: value, enumerable: true, configurable: true, writable: true });\n} else {\nobj[key] = value;\n}\nreturn obj;\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7 before 7.20, swc",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 3), @as(u8, 0), @as(u8, 1) ],
        shape: .PublicFieldWithConvertedKey,
        text: "function(obj, key, value) {\nkey = _toPropertyKey(key);\nif (key in obj) {\nObject.defineProperty(obj, key, { value: value, enumerable: true, configurable: true, writable: true });\n} else {\nobj[key] = value;\n}\nreturn obj;\n}",
        references: REFS_34[0..],
        origin: "babel 7.20.6 to 7.24.5",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 1), @as(u8, 0), @as(u8, 3) ],
        shape: .PublicFieldWithConvertedKey,
        text: "function(e, r, t) {\nreturn (r = _toPropertyKey(r)) in e ? Object.defineProperty(e, r, { value: t, enumerable: !0, configurable: !0, writable: !0 }) : e[r] = t, e;\n}",
        references: REFS_35[0..],
        origin: "babel 7.24.6 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .PossibleConstructorReturnOrThis,
        text: "function(self, call) {\nif (!self) {\nthrow new ReferenceError(\"this hasn't been initialised - super() hasn't been called\");\n}\nreturn call && (typeof call === \"object\" || typeof call === \"function\") ? call : self;\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 6, where typeof is not transformed",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .PossibleConstructorReturnOrThis,
        text: "function(self, call) {\nif (call && (typeof call === \"object\" || typeof call === \"function\")) {\nreturn call;\n}\nreturn _assertThisInitialized(self);\n}",
        references: REFS_37[0..],
        origin: "babel 7 before 7.16, where typeof is not transformed",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .PossibleConstructorReturnChecked,
        text: "function(self, call) {\nif (call && (typeof call === \"object\" || typeof call === \"function\")) {\nreturn call;\n} else if (call !== void 0) {\nthrow new TypeError(\"Derived constructors may only return object or undefined\");\n}\nreturn _assertThisInitialized(self);\n}",
        references: REFS_38[0..],
        origin: "babel 7.16 to 7.23, where typeof is not transformed",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 3), @as(u8, 0), @as(u8, 4) ],
        shape: .PossibleConstructorReturnChecked,
        text: "function(t, e) {\nif (e && (\"object\" == typeof e || \"function\" == typeof e)) return e;\nif (void 0 !== e) throw new TypeError(\"Derived constructors may only return object or undefined\");\nreturn _assertThisInitialized(t);\n}",
        references: REFS_39[0..],
        origin: "babel 7.24 and after, where typeof is not transformed",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .PossibleConstructorReturnOrThis,
        text: "function(self, call) {\nif (!self) {\nthrow new ReferenceError(\"this hasn't been initialised - super() hasn't been called\");\n}\nreturn call && (_typeof(call) === \"object\" || typeof call === \"function\") ? call : self;\n}",
        references: REFS_40[0..],
        origin: "babel 6",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .PossibleConstructorReturnOrThis,
        text: "function(self, call) {\nif (call && (_typeof(call) === \"object\" || typeof call === \"function\")) {\nreturn call;\n}\nreturn _assertThisInitialized(self);\n}",
        references: REFS_41[0..],
        origin: "babel 7 before 7.16",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .PossibleConstructorReturnChecked,
        text: "function(self, call) {\nif (call && (_typeof(call) === \"object\" || typeof call === \"function\")) {\nreturn call;\n} else if (call !== void 0) {\nthrow new TypeError(\"Derived constructors may only return object or undefined\");\n}\nreturn _assertThisInitialized(self);\n}",
        references: REFS_42[0..],
        origin: "babel 7.16 to 7.23",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 3), @as(u8, 0), @as(u8, 4) ],
        shape: .PossibleConstructorReturnChecked,
        text: "function(t, e) {\nif (e && (\"object\" == _typeof(e) || \"function\" == typeof e)) return e;\nif (void 0 !== e) throw new TypeError(\"Derived constructors may only return object or undefined\");\nreturn _assertThisInitialized(t);\n}",
        references: REFS_43[0..],
        origin: "babel 7.24 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .AssertThisInitializedReturnsThis,
        text: "function(self) {\nif (self === void 0) {\nthrow new ReferenceError(\"this hasn't been initialised - super() hasn't been called\");\n}\nreturn self;\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 1), @as(u8, 0), @as(u8, 3) ],
        shape: .CallSuperConstructsParent,
        text: "function(t, o, e) {\nreturn o = _getPrototypeOf(o), _possibleConstructorReturn(t, _isNativeReflectConstruct() ? Reflect.construct(o, e || [], _getPrototypeOf(t).constructor) : o.apply(t, e));\n}",
        references: REFS_45[0..],
        origin: "babel 7.24 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 2), @as(u8, 0), @as(u8, 1) ],
        shape: .CallSuperConstructsParent,
        text: "function(_this, derived, args) {\nderived = _getPrototypeOf(derived);\nreturn _possibleConstructorReturn(_this, _isNativeReflectConstruct() ? Reflect.construct(derived, args || [], _getPrototypeOf(_this).constructor) : derived.apply(_this, args));\n}",
        references: REFS_46[0..],
        origin: "babel 7.23",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 2), @as(u8, 0), @as(u8, 2) ],
        shape: .CreateSuperConstructsParent,
        text: "function(Derived) {\nvar hasNativeReflectConstruct = _isNativeReflectConstruct();\nreturn function _createSuperInternal() {\nvar Super = _getPrototypeOf(Derived), result;\nif (hasNativeReflectConstruct) {\nvar NewTarget = _getPrototypeOf(this).constructor;\nresult = Reflect.construct(Super, arguments, NewTarget);\n} else {\nresult = Super.apply(this, arguments);\n}\nreturn _possibleConstructorReturn(this, result);\n};\n}",
        references: REFS_47[0..],
        origin: "babel 7.9 to 7.22",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 0), @as(u8, 4) ],
        shape: .ClassCallCheckByInstanceOf,
        text: "function(instance, Constructor) {\nif (!(instance instanceof Constructor)) {\nthrow new TypeError(\"Cannot call a class as a function\");\n}\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 6 and 7",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 1), @as(u8, 0), @as(u8, 3) ],
        shape: .GetPrototypeOfReplacesItself,
        text: "function _getPrototypeOf(t) {\nreturn _getPrototypeOf = Object.setPrototypeOf ? Object.getPrototypeOf.bind() : function (t) {\nreturn t.__proto__ || Object.getPrototypeOf(t);\n}, _getPrototypeOf(t);\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.24 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 2), @as(u8, 0), @as(u8, 1) ],
        shape: .GetPrototypeOfReplacesItself,
        text: "function _getPrototypeOf(o) {\n_getPrototypeOf = Object.setPrototypeOf ? Object.getPrototypeOf.bind() : function _getPrototypeOf(o) {\nreturn o.__proto__ || Object.getPrototypeOf(o);\n};\nreturn _getPrototypeOf(o);\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.18 to 7.23",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 2), @as(u8, 0), @as(u8, 1) ],
        shape: .GetPrototypeOfReplacesItself,
        text: "function _getPrototypeOf(o) {\n_getPrototypeOf = Object.setPrototypeOf ? Object.getPrototypeOf : function _getPrototypeOf(o) {\nreturn o.__proto__ || Object.getPrototypeOf(o);\n};\nreturn _getPrototypeOf(o);\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.0 to 7.17",
    },
    PublishedFunction{
        signature: [ @as(u8, 0), @as(u8, 2), @as(u8, 0), @as(u8, 11) ],
        shape: .IsNativeReflectConstructByTrial,
        text: "function _isNativeReflectConstruct() {\ntry {\nvar t = !Boolean.prototype.valueOf.call(Reflect.construct(Boolean, [], function () {}));\n} catch (t) {}\nreturn (_isNativeReflectConstruct = function () {\nreturn !!t;\n})();\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.23 and after, where functions are not named, and by terser",
    },
    PublishedFunction{
        signature: [ @as(u8, 0), @as(u8, 2), @as(u8, 0), @as(u8, 11) ],
        shape: .IsNativeReflectConstructByTrial,
        text: "function _isNativeReflectConstruct() {\ntry {\nvar t = !Boolean.prototype.valueOf.call(Reflect.construct(Boolean, [], function () {}));\n} catch (t) {}\nreturn (_isNativeReflectConstruct = function _isNativeReflectConstruct() {\nreturn !!t;\n})();\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.23 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 0), @as(u8, 4), @as(u8, 0), @as(u8, 4) ],
        shape: .IsNativeReflectConstructByTrial,
        text: "function _isNativeReflectConstruct() {\nif (typeof Reflect === \"undefined\" || !Reflect.construct) return false;\nif (Reflect.construct.sham) return false;\nif (typeof Proxy === \"function\") return true;\ntry {\nBoolean.prototype.valueOf.call(Reflect.construct(Boolean, [], function () {}));\nreturn true;\n} catch (e) {\nreturn false;\n}\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.12 to 7.22",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 0), @as(u8, 5) ],
        shape: .DefinePropertiesOfDescriptors,
        text: "function(target, props) {\nfor (var i = 0; i < props.length; i++) {\nvar descriptor = props[i];\ndescriptor.enumerable = descriptor.enumerable || false;\ndescriptor.configurable = true;\nif (\"value\" in descriptor) descriptor.writable = true;\nObject.defineProperty(target, descriptor.key, descriptor);\n}\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7 before 7.20, swc",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 3), @as(u8, 0), @as(u8, 4) ],
        shape: .CreateClassDefinesBothSides,
        text: "function(Constructor, protoProps, staticProps) {\nif (protoProps) _defineProperties(Constructor.prototype, protoProps);\nif (staticProps) _defineProperties(Constructor, staticProps);\nreturn Constructor;\n}",
        references: REFS_56[0..],
        origin: "babel 7 before 7.18, swc",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 4), @as(u8, 0), @as(u8, 4) ],
        shape: .CreateClassDefinesBothSidesAndLocksPrototype,
        text: "function(Constructor, protoProps, staticProps) {\nif (protoProps) _defineProperties(Constructor.prototype, protoProps);\nif (staticProps) _defineProperties(Constructor, staticProps);\nObject.defineProperty(Constructor, \"prototype\", { writable: false });\nreturn Constructor;\n}",
        references: REFS_57[0..],
        origin: "babel 7.18 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 0), @as(u8, 5) ],
        shape: .DefinePropertiesOfDescriptorsUnderConvertedKeys,
        text: "function(target, props) {\nfor (var i = 0; i < props.length; i++) {\nvar descriptor = props[i];\ndescriptor.enumerable = descriptor.enumerable || false;\ndescriptor.configurable = true;\nif (\"value\" in descriptor) descriptor.writable = true;\nObject.defineProperty(target, _toPropertyKey(descriptor.key), descriptor);\n}\n}",
        references: REFS_58[0..],
        origin: "babel 7.20.6 to 7.24.5",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 0), @as(u8, 5) ],
        shape: .DefinePropertiesOfDescriptorsUnderConvertedKeys,
        text: "function(e, r) {\nfor (var t = 0; t < r.length; t++) {\nvar o = r[t];\no.enumerable = o.enumerable || !1, o.configurable = !0, \"value\" in o && (o.writable = !0), Object.defineProperty(e, _toPropertyKey(o.key), o);\n}\n}",
        references: REFS_59[0..],
        origin: "babel 7.24.6 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 1), @as(u8, 0), @as(u8, 3) ],
        shape: .CreateClassDefinesBothSidesAndLocksPrototype,
        text: "function(e, r, t) {\nreturn r && _defineProperties(e.prototype, r), t && _defineProperties(e, t), Object.defineProperty(e, \"prototype\", { writable: !1 }), e;\n}",
        references: REFS_60[0..],
        origin: "babel 7.24.6 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 1), @as(u8, 0), @as(u8, 3) ],
        shape: .CreateClassDefinesAndLocksPrototype,
        text: "function(e, r, t) {\nreturn r && _defineProperties(e.prototype, r), Object.defineProperty(e, \"prototype\", { writable: !1 }), e;\n}",
        references: REFS_61[0..],
        origin: "babel 7.24.6 and after, its static side left out by rollup",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 0), @as(u8, 3) ],
        shape: .CreateClassDefinesAndLocksPrototype,
        text: "function(e, r) {\nreturn r && _defineProperties(e.prototype, r), Object.defineProperty(e, \"prototype\", { writable: !1 }), e;\n}",
        references: REFS_62[0..],
        origin: "babel 7.24.6 and after, its static side left out by rollup",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 3), @as(u8, 0), @as(u8, 4) ],
        shape: .CreateClassDefinesAndLocksPrototype,
        text: "function(Constructor, protoProps, staticProps) {\nif (protoProps) _defineProperties(Constructor.prototype, protoProps);\nObject.defineProperty(Constructor, \"prototype\", { writable: false });\nreturn Constructor;\n}",
        references: REFS_63[0..],
        origin: "babel 7.18 and after, its static side left out by rollup",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .CreateClassDefinesPrototype,
        text: "function(Constructor, protoProps, staticProps) {\nif (protoProps) _defineProperties(Constructor.prototype, protoProps);\nreturn Constructor;\n}",
        references: REFS_64[0..],
        origin: "babel 7 before 7.18, its static side left out by rollup",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 3), @as(u8, 0), @as(u8, 4) ],
        shape: .CreateClassDefinesAndLocksPrototype,
        text: "function(Constructor, protoProps) {\nif (protoProps) _defineProperties(Constructor.prototype, protoProps);\nObject.defineProperty(Constructor, \"prototype\", { writable: false });\nreturn Constructor;\n}",
        references: REFS_65[0..],
        origin: "babel 7.18 and after, its static side left out by rollup",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .CreateClassDefinesPrototype,
        text: "function(Constructor, protoProps) {\nif (protoProps) _defineProperties(Constructor.prototype, protoProps);\nreturn Constructor;\n}",
        references: REFS_66[0..],
        origin: "babel 7 before 7.18, its static side left out by rollup",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 2), @as(u8, 0), @as(u8, 2) ],
        shape: .ToPropertyKeyAnswersSymbolOrText,
        text: "function(arg) {\nvar key = _toPrimitive(arg, \"string\");\nreturn _typeof(key) === \"symbol\" ? key : String(key);\n}",
        references: REFS_67[0..],
        origin: "babel 7.20.6 to 7.23",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 2), @as(u8, 0), @as(u8, 2) ],
        shape: .ToPropertyKeyAnswersSymbolOrText,
        text: "function(t) {\nvar i = _toPrimitive(t, \"string\");\nreturn \"symbol\" == _typeof(i) ? i : String(i);\n}",
        references: REFS_68[0..],
        origin: "babel 7.24.0 to 7.24.4",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 2), @as(u8, 0), @as(u8, 2) ],
        shape: .ToPropertyKeyAnswersSymbolOrText,
        text: "function(t) {\nvar i = _toPrimitive(t, \"string\");\nreturn \"symbol\" == _typeof(i) ? i : i + \"\";\n}",
        references: REFS_69[0..],
        origin: "babel 7.24.5 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 4), @as(u8, 0), @as(u8, 4) ],
        shape: .ToPrimitiveAsksMethodOfObject,
        text: "function(input, hint) {\nif (_typeof(input) !== \"object\" || input === null) return input;\nvar prim = input[Symbol.toPrimitive];\nif (prim !== undefined) {\nvar res = prim.call(input, hint || \"default\");\nif (_typeof(res) !== \"object\") return res;\nthrow new TypeError(\"@@toPrimitive must return a primitive value.\");\n}\nreturn (hint === \"string\" ? String : Number)(input);\n}",
        references: REFS_70[0..],
        origin: "babel 7.20.6 to 7.23",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 4), @as(u8, 0), @as(u8, 4) ],
        shape: .ToPrimitiveAsksMethodOfObject,
        text: "function(t, r) {\nif (\"object\" != _typeof(t) || !t) return t;\nvar e = t[Symbol.toPrimitive];\nif (void 0 !== e) {\nvar i = e.call(t, r || \"default\");\nif (\"object\" != _typeof(i)) return i;\nthrow new TypeError(\"@@toPrimitive must return a primitive value.\");\n}\nreturn (\"string\" === r ? String : Number)(t);\n}",
        references: REFS_71[0..],
        origin: "babel 7.24.0 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 2), @as(u8, 0), @as(u8, 2) ],
        shape: .ToPropertyKeyAnswersSymbolOrText,
        text: "function(arg) {\nvar key = _toPrimitive(arg, \"string\");\nreturn typeof key === \"symbol\" ? key : String(key);\n}",
        references: REFS_72[0..],
        origin: "babel 7.20.6 to 7.23, where typeof is not transformed: luxon 3",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 2), @as(u8, 0), @as(u8, 2) ],
        shape: .ToPropertyKeyAnswersSymbolOrText,
        text: "function(t) {\nvar i = _toPrimitive(t, \"string\");\nreturn \"symbol\" == typeof i ? i : i + \"\";\n}",
        references: REFS_73[0..],
        origin: "babel 7.24.5 and after, where typeof is not transformed: validator 13",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 4), @as(u8, 0), @as(u8, 4) ],
        shape: .ToPrimitiveAsksMethodOfObject,
        text: "function(input, hint) {\nif (typeof input !== \"object\" || input === null) return input;\nvar prim = input[Symbol.toPrimitive];\nif (prim !== undefined) {\nvar res = prim.call(input, hint || \"default\");\nif (typeof res !== \"object\") return res;\nthrow new TypeError(\"@@toPrimitive must return a primitive value.\");\n}\nreturn (hint === \"string\" ? String : Number)(input);\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.20.6 to 7.23, where typeof is not transformed: luxon 3",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 4), @as(u8, 0), @as(u8, 4) ],
        shape: .ToPrimitiveAsksMethodOfObject,
        text: "function(t, r) {\nif (\"object\" != typeof t || !t) return t;\nvar e = t[Symbol.toPrimitive];\nif (void 0 !== e) {\nvar i = e.call(t, r || \"default\");\nif (\"object\" != typeof i) return i;\nthrow new TypeError(\"@@toPrimitive must return a primitive value.\");\n}\nreturn (\"string\" === r ? String : Number)(t);\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.24.0 and after, where typeof is not transformed: validator 13",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 4), @as(u8, 0), @as(u8, 4) ],
        shape: .ToPrimitiveAsksMethodOfObject,
        text: "function(t, r) {\nif (\"object\" != typeof t || !t) return t;\nvar e = t[Symbol.toPrimitive];\nif (void 0 !== e) {\nvar i = e.call(t, r);\nif (\"object\" != typeof i) return i;\nthrow new TypeError(\"@@toPrimitive must return a primitive value.\");\n}\nreturn (String)(t);\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.24.0 and after, the hint known to rollup, where typeof is not transformed",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 4), @as(u8, 0), @as(u8, 4) ],
        shape: .ToPrimitiveAsksMethodOfObject,
        text: "function(t, r) {\nif (\"object\" != _typeof(t) || !t) return t;\nvar e = t[Symbol.toPrimitive];\nif (void 0 !== e) {\nvar i = e.call(t, r);\nif (\"object\" != _typeof(i)) return i;\nthrow new TypeError(\"@@toPrimitive must return a primitive value.\");\n}\nreturn (String)(t);\n}",
        references: REFS_77[0..],
        origin: "babel 7.24.0 and after, the hint known to rollup",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 4), @as(u8, 0), @as(u8, 4) ],
        shape: .ToPrimitiveAsksMethodOfObject,
        text: "function(t, r) {\nif (\"object\" != typeof t || !t) return t;\nvar e = t[Symbol.toPrimitive];\nif (void 0 !== e) {\nvar i = e.call(t, r || \"default\");\nif (\"object\" != typeof i) return i;\nthrow new TypeError(\"@@toPrimitive must return a primitive value.\");\n}\nreturn (String)(t);\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.24.0 and after, the hint known to rollup, where typeof is not transformed",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 4), @as(u8, 0), @as(u8, 4) ],
        shape: .ToPrimitiveAsksMethodOfObject,
        text: "function(t, r) {\nif (\"object\" != _typeof(t) || !t) return t;\nvar e = t[Symbol.toPrimitive];\nif (void 0 !== e) {\nvar i = e.call(t, r || \"default\");\nif (\"object\" != _typeof(i)) return i;\nthrow new TypeError(\"@@toPrimitive must return a primitive value.\");\n}\nreturn (String)(t);\n}",
        references: REFS_79[0..],
        origin: "babel 7.24.0 and after, the hint known to rollup",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 4), @as(u8, 0), @as(u8, 4) ],
        shape: .ToPrimitiveAsksMethodOfObject,
        text: "function(t, e) {\nif (\"object\" != _typeof(t) || !t) return t;\nvar r;\nif (\"undefined\" != typeof Symbol && void 0 !== (r = t[Symbol.toPrimitive])) {\nvar i = r.call(t, e || \"default\");\nif (\"object\" != _typeof(i)) return i;\nthrow new TypeError(\"@@toPrimitive must return a primitive value.\");\n}\nreturn (\"string\" === e ? String : Number)(t);\n}",
        references: REFS_80[0..],
        origin: "@babel/runtime 7.29",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 2), @as(u8, 0), @as(u8, 0) ],
        shape: .TypeofAnswersSymbolForSymbols,
        text: "function _typeof(o) {\n\"@babel/helpers - typeof\";\nreturn _typeof = \"function\" == typeof Symbol && \"symbol\" == typeof Symbol.iterator ? function (o) {\nreturn typeof o;\n} : function (o) {\nreturn o && \"function\" == typeof Symbol && o.constructor === Symbol && o !== Symbol.prototype ? \"symbol\" : typeof o;\n}, _typeof(o);\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.16 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .TypeofAnswersSymbolForSymbols,
        text: "function _typeof(obj) {\nif (typeof Symbol === \"function\" && typeof Symbol.iterator === \"symbol\") {\n_typeof = function _typeof(obj) {\nreturn typeof obj;\n};\n} else {\n_typeof = function _typeof(obj) {\nreturn obj && typeof Symbol === \"function\" && obj.constructor === Symbol && obj !== Symbol.prototype ? \"symbol\" : typeof obj;\n};\n}\nreturn _typeof(obj);\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.0 to 7.7: debug 4, @webassemblyjs 1.11",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 3), @as(u8, 0), @as(u8, 0) ],
        shape: .TypeofAnswersSymbolForSymbols,
        text: "function _typeof(obj) {\n\"@babel/helpers - typeof\";\nif (typeof Symbol === \"function\" && typeof Symbol.iterator === \"symbol\") {\n_typeof = function _typeof(obj) {\nreturn typeof obj;\n};\n} else {\n_typeof = function _typeof(obj) {\nreturn obj && typeof Symbol === \"function\" && obj.constructor === Symbol && obj !== Symbol.prototype ? \"symbol\" : typeof obj;\n};\n}\nreturn _typeof(obj);\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.8 to 7.15",
    },
    PublishedFunction{
        signature: [ @as(u8, 0), @as(u8, 1), @as(u8, 0), @as(u8, 3) ],
        shape: .AssignReplacesItself,
        text: "function _extends() {\nreturn _extends = Object.assign ? Object.assign.bind() : function (n) {\nfor (var e = 1; e < arguments.length; e++) {\nvar t = arguments[e];\nfor (var r in t) ({}).hasOwnProperty.call(t, r) && (n[r] = t[r]);\n}\nreturn n;\n}, _extends.apply(null, arguments);\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.24 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 0), @as(u8, 2), @as(u8, 0), @as(u8, 1) ],
        shape: .AssignReplacesItself,
        text: "function _extends() {\n_extends = Object.assign ? Object.assign.bind() : function (target) {\nfor (var i = 1; i < arguments.length; i++) {\nvar source = arguments[i];\nfor (var key in source) {\nif (Object.prototype.hasOwnProperty.call(source, key)) {\ntarget[key] = source[key];\n}\n}\n}\nreturn target;\n};\nreturn _extends.apply(this, arguments);\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.17 to 7.23",
    },
    PublishedFunction{
        signature: [ @as(u8, 0), @as(u8, 2), @as(u8, 0), @as(u8, 1) ],
        shape: .AssignReplacesItself,
        text: "function _extends() {\n_extends = Object.assign || function (target) {\nfor (var i = 1; i < arguments.length; i++) {\nvar source = arguments[i];\nfor (var key in source) {\nif (Object.prototype.hasOwnProperty.call(source, key)) {\ntarget[key] = source[key];\n}\n}\n}\nreturn target;\n};\nreturn _extends.apply(this, arguments);\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.0 to 7.16",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 0), @as(u8, 6) ],
        shape: .ExportStarBindsNamesTheTargetLacks,
        text: "function(m, o) {\nfor (var p in m) if (p !== \"default\" && !Object.prototype.hasOwnProperty.call(o, p)) __createBinding(o, m, p);\n}",
        references: REFS_87[0..],
        origin: "tslib 2.0.1 to 2.8.1; typescript 4.0 to 6.0",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 3), @as(u8, 0), @as(u8, 4) ],
        shape: .ExportStarInLineDefinesGettersForNamesThatDiffer,
        text: "function (key) {\nif (key === \"default\" || key === \"__esModule\") return;\nif (key in exports && exports[key] === _x[key]) return;\nObject.defineProperty(exports, key, {\nenumerable: true,\nget: function () {\nreturn _x[key];\n}\n});\n}",
        references: REFS_88[0..],
        origin: "babel 7.9 and after, a file without names of its own",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 4), @as(u8, 0), @as(u8, 4) ],
        shape: .ExportStarInlineIfDifferent,
        text: "function (key) {\nif (key === \"default\" || key === \"__esModule\") return;\nif (Object.prototype.hasOwnProperty.call(_exportNames, key)) return;\nif (key in exports && exports[key] === _x[key]) return;\nObject.defineProperty(exports, key, {\nenumerable: true,\nget: function () {\nreturn _x[key];\n}\n});\n}",
        references: REFS_89[0..],
        origin: "babel 7.9 and after, a file with names of its own",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 3), @as(u8, 0), @as(u8, 4) ],
        shape: .ExportStarInLineDefinesGettersForNamesThatDiffer,
        text: "function (key) {\nif (key === \"default\" || key === \"__esModule\") return;\nif (key in exports && exports[key] === _x[key]) return;\nObject.defineProperty(exports, key, {\nenumerable: true,\nget: function get() {\nreturn _x[key];\n}\n});\n}",
        references: REFS_90[0..],
        origin: "babel 7.9 and after with names of functions, a file without names of its own",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 4), @as(u8, 0), @as(u8, 4) ],
        shape: .ExportStarInlineIfDifferent,
        text: "function (key) {\nif (key === \"default\" || key === \"__esModule\") return;\nif (Object.prototype.hasOwnProperty.call(_exportNames, key)) return;\nif (key in exports && exports[key] === _x[key]) return;\nObject.defineProperty(exports, key, {\nenumerable: true,\nget: function get() {\nreturn _x[key];\n}\n});\n}",
        references: REFS_91[0..],
        origin: "babel 7.9 and after with names of functions, a file with names of its own",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .ExportStarInline,
        text: "function (key) {\nif (key === \"default\" || key === \"__esModule\") return;\nObject.defineProperty(exports, key, {\nenumerable: true,\nget: function () {\nreturn _x[key];\n}\n});\n}",
        references: REFS_92[0..],
        origin: "babel 7.0 to 7.8, a file without names of its own",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .ExportStarInline,
        text: "function (key) {\nif (key === \"default\" || key === \"__esModule\") return;\nObject.defineProperty(exports, key, {\nenumerable: true,\nget: function get() {\nreturn _x[key];\n}\n});\n}",
        references: REFS_93[0..],
        origin: "babel 6; babel 7.0 to 7.8 with names of functions, a file without names of its own",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 3), @as(u8, 0), @as(u8, 4) ],
        shape: .ExportStarInlineIfUnlisted,
        text: "function (key) {\nif (key === \"default\" || key === \"__esModule\") return;\nif (Object.prototype.hasOwnProperty.call(_exportNames, key)) return;\nObject.defineProperty(exports, key, {\nenumerable: true,\nget: function () {\nreturn _x[key];\n}\n});\n}",
        references: REFS_94[0..],
        origin: "babel 7.0 to 7.8, a file with names of its own",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 3), @as(u8, 0), @as(u8, 4) ],
        shape: .ExportStarInlineIfUnlisted,
        text: "function (key) {\nif (key === \"default\" || key === \"__esModule\") return;\nif (Object.prototype.hasOwnProperty.call(_exportNames, key)) return;\nObject.defineProperty(exports, key, {\nenumerable: true,\nget: function get() {\nreturn _x[key];\n}\n});\n}",
        references: REFS_95[0..],
        origin: "babel 7.0 to 7.8 with names of functions, a file with names of its own",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 1), @as(u8, 0), @as(u8, 4) ],
        shape: .ExportStarInlineIfMissing,
        text: "function (k) {\nif (k !== 'default' && !Object.prototype.hasOwnProperty.call(exports, k)) Object.defineProperty(exports, k, {\nenumerable: true,\nget: function () { return _x[k]; }\n});\n}",
        references: REFS_96[0..],
        origin: "rollup 3 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 2), @as(u8, 0), @as(u8, 1) ],
        shape: .ExportStarOfKeysIfMissing,
        text: "function _export_star(from, to) {\nObject.keys(from).forEach(function(k) {\nif (k !== \"default\" && !Object.prototype.hasOwnProperty.call(to, k)) {\nObject.defineProperty(to, k, {\nenumerable: true,\nget: function() {\nreturn from[k];\n}\n});\n}\n});\nreturn from;\n}",
        references: EMPTY_REFS[0..0],
        origin: "swc 1.2.206 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 4), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .CreateBindingDefinesGetter,
        text: "function(o, m, k, k2) {\nif (k2 === undefined) k2 = k;\nObject.defineProperty(o, k2, { enumerable: true, get: function() { return m[k]; } });\n}",
        references: EMPTY_REFS[0..0],
        origin: "tslib 1.12.0, 2.0.0 to 2.3.1; typescript 3.9 to 4.5",
    },
    PublishedFunction{
        signature: [ @as(u8, 4), @as(u8, 4), @as(u8, 0), @as(u8, 4) ],
        shape: .CreateBindingReusesDescriptor,
        text: "function(o, m, k, k2) {\nif (k2 === undefined) k2 = k;\nvar desc = Object.getOwnPropertyDescriptor(m, k);\nif (!desc || (\"get\" in desc ? !m.__esModule : desc.writable || desc.configurable)) {\ndesc = { enumerable: true, get: function() { return m[k]; } };\n}\nObject.defineProperty(o, k2, desc);\n}",
        references: EMPTY_REFS[0..0],
        origin: "tslib 2.4.0 to 2.8.1; typescript 4.6 to 6.0",
    },
    PublishedFunction{
        signature: [ @as(u8, 4), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .CreateBindingCopiesValue,
        text: "function(o, m, k, k2) {\nif (k2 === undefined) k2 = k;\no[k2] = m[k];\n}",
        references: EMPTY_REFS[0..0],
        origin: "tslib 1.12.0 to 2.8.1; typescript 3.9 to 6.0",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .ClassPrivateFieldGetFromWeakMap,
        text: "function (receiver, privateMap) {\nif (!privateMap.has(receiver)) {\nthrow new TypeError(\"attempted to get private field on non-instance\");\n}\nreturn privateMap.get(receiver);\n}",
        references: EMPTY_REFS[0..0],
        origin: "tslib 1.11.0 to 2.1.0; typescript 3.8 to 4.2",
    },
    PublishedFunction{
        signature: [ @as(u8, 4), @as(u8, 3), @as(u8, 0), @as(u8, 4) ],
        shape: .ClassPrivateFieldGetByKind,
        text: "function (receiver, state, kind, f) {\nif (kind === \"a\" && !f) throw new TypeError(\"Private accessor was defined without a getter\");\nif (typeof state === \"function\" ? receiver !== state || !f : !state.has(receiver)) throw new TypeError(\"Cannot read private member from an object whose class did not declare it\");\nreturn kind === \"m\" ? f : kind === \"a\" ? f.call(receiver) : f ? f.value : state.get(receiver);\n}",
        references: EMPTY_REFS[0..0],
        origin: "tslib 2.2.0 to 2.8.1; typescript 4.3 to 6.0",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 3), @as(u8, 0), @as(u8, 4) ],
        shape: .ClassPrivateFieldSetInWeakMap,
        text: "function (receiver, privateMap, value) {\nif (!privateMap.has(receiver)) {\nthrow new TypeError(\"attempted to set private field on non-instance\");\n}\nprivateMap.set(receiver, value);\nreturn value;\n}",
        references: EMPTY_REFS[0..0],
        origin: "tslib 1.11.0 to 2.1.0; typescript 3.8 to 4.2",
    },
    PublishedFunction{
        signature: [ @as(u8, 5), @as(u8, 4), @as(u8, 0), @as(u8, 4) ],
        shape: .ClassPrivateFieldSetByKind,
        text: "function (receiver, state, value, kind, f) {\nif (kind === \"m\") throw new TypeError(\"Private method is not writable\");\nif (kind === \"a\" && !f) throw new TypeError(\"Private accessor was defined without a setter\");\nif (typeof state === \"function\" ? receiver !== state || !f : !state.has(receiver)) throw new TypeError(\"Cannot write private member to an object whose class did not declare it\");\nreturn (kind === \"a\" ? f.call(receiver, value) : f ? f.value = value : state.set(receiver, value)), value;\n}",
        references: EMPTY_REFS[0..0],
        origin: "tslib 2.2.0 to 2.8.1; typescript 4.3 to 6.0",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 2), @as(u8, 0), @as(u8, 4) ],
        shape: .ClassPrivateFieldInAsksStateOrComparesConstructor,
        text: "function(state, receiver) {\nif (receiver === null || (typeof receiver !== \"object\" && typeof receiver !== \"function\")) throw new TypeError(\"Cannot use 'in' operator on non-object\");\nreturn typeof state === \"function\" ? receiver === state : state.has(receiver);\n}",
        references: EMPTY_REFS[0..0],
        origin: "typescript 4.5 to 6.0; tslib 2.4.0 to 2.8.1",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 255), @as(u8, 1), @as(u8, 1) ],
        shape: .MarkAsModuleDefinesFlag,
        text: "(target) => __defProp(target, \"__esModule\", {value: true})",
        references: REFS_106[0..],
        origin: "esbuild 0.8 to 0.13",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 1), @as(u8, 6) ],
        shape: .ExportDefinesGetters,
        text: "(target, all) => {\nfor (var name in all)\n__defProp(target, name, {get: all[name], enumerable: true});\n}",
        references: REFS_107[0..],
        origin: "esbuild 0.8 to 0.11, 0.14 to 0.28; rolldown 1.0.0-beta.18 to 1.0.0-beta.35, 1.2.12",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 0), @as(u8, 6) ],
        shape: .ExportDefinesGetters,
        text: "function _export(target, all) {\nfor(var name in all)Object.defineProperty(target, name, {\nenumerable: true,\nget: all[name]\n});\n}",
        references: EMPTY_REFS[0..0],
        origin: "swc 1.2.206 to 1.15; next 13.0 to 16.0",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 0), @as(u8, 6) ],
        shape: .ExportGettersOfLiteral,
        text: "function _export(target, all) {\nfor(var name in all)Object.defineProperty(target, name, {\nenumerable: true,\nget: Object.getOwnPropertyDescriptor(all, name).get\n});\n}",
        references: EMPTY_REFS[0..0],
        origin: "swc 1.13 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 1), @as(u8, 6) ],
        shape: .ExportGettersIfMissing,
        text: "(exports, definition) => {\nfor (var key in definition) {\nif (__webpack_require__.o(definition, key) && !__webpack_require__.o(exports, key)) {\nObject.defineProperty(exports, key, { enumerable: true, get: definition[key] });\n}\n}\n}",
        references: REFS_110[0..],
        origin: "webpack 5; rspack 1",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 1), @as(u8, 6) ],
        shape: .ExportGettersIfMissing,
        text: "(e, t) => {\nfor (var r in t) n.o(t, r) && !n.o(e, r) && Object.defineProperty(e, r, { enumerable: !0, get: t[r] });\n}",
        references: REFS_111[0..],
        origin: "webpack 5, minified by terser",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 2), @as(u8, 1), @as(u8, 4) ],
        shape: .MarkAsModuleWithTag,
        text: "(exports) => {\nif (typeof Symbol !== \"undefined\" && Symbol.toStringTag) {\nObject.defineProperty(exports, Symbol.toStringTag, { value: \"Module\" });\n}\nObject.defineProperty(exports, \"__esModule\", { value: true });\n}",
        references: EMPTY_REFS[0..0],
        origin: "webpack 5; rspack 1",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 2), @as(u8, 1), @as(u8, 1) ],
        shape: .MarkAsModuleWithTag,
        text: "(e) => {\n\"undefined\" != typeof Symbol && Symbol.toStringTag && Object.defineProperty(e, Symbol.toStringTag, { value: \"Module\" }), Object.defineProperty(e, \"__esModule\", { value: !0 });\n}",
        references: EMPTY_REFS[0..0],
        origin: "webpack 5, minified by terser",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 255), @as(u8, 1), @as(u8, 1) ],
        shape: .HasOwnByObjectPrototype,
        text: "(obj, prop) => Object.prototype.hasOwnProperty.call(obj, prop)",
        references: EMPTY_REFS[0..0],
        origin: "webpack 5; rspack 1",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 2), @as(u8, 1), @as(u8, 1) ],
        shape: .ExportMarksModuleAndDefinesGetters,
        text: "(target, all) => {\n__markAsModule(target);\nfor (var name in all)\n__defProp(target, name, { get: all[name], enumerable: true });\n}",
        references: REFS_115[0..],
        origin: "esbuild 0.12 to 0.13",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 1), @as(u8, 6) ],
        shape: .ExportDefinesGettersAndSettersOfTheLastName,
        text: "(target, all) => {\nfor (var name in all)\n__defProp(target, name, {\nget: all[name],\nenumerable: true,\nconfigurable: true,\nset: (newValue) => (all[name] = () => newValue),\n});\n}",
        references: REFS_116[0..],
        origin: "bun 1.0.0 to 1.3.9",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 1), @as(u8, 6) ],
        shape: .ExportDefinesGettersAndBoundSetters,
        text: "(target, all) => {\nfor (var name in all)\n__defProp(target, name, {\nget: all[name],\nenumerable: true,\nconfigurable: true,\nset: __exportSetter.bind(all, name),\n});\n}",
        references: REFS_117[0..],
        origin: "bun 1.3.10 to 1.4.3",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 1), @as(u8, 6) ],
        shape: .ExportDefinesConfigurableGetters,
        text: "(target, all) => {\nfor (var name in all)\n__defProp(target, name, {\nget: all[name],\nenumerable: true,\nconfigurable: true,\n});\n}",
        references: REFS_118[0..],
        origin: "bun 1.5.0",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 0), @as(u8, 1) ],
        shape: .ExportSetterStoresBoundReturnValue,
        text: "function __exportSetter(name, newValue) {\nthis[name] = __returnValue.bind(null, newValue);\n}",
        references: REFS_119[0..],
        origin: "bun 1.3.10 to 1.4.3",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 255), @as(u8, 1), @as(u8, 0) ],
        shape: .ReturnValueReturnsArgument,
        text: "v => v",
        references: EMPTY_REFS[0..0],
        origin: "bun 1.3.10 to 1.4.3",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 255), @as(u8, 1), @as(u8, 3) ],
        shape: .RequireFactoryPrefersRequire,
        text: "(x) => typeof require !== \"undefined\" ? require : typeof Proxy !== \"undefined\" ? new Proxy(x, {\nget: (a, b) => (typeof require !== \"undefined\" ? require : a)[b]\n}) : x",
        references: EMPTY_REFS[0..0],
        origin: "esbuild 0.12 to 0.28; bun 1.1.10 to 1.4.2; rolldown 1.0.0-beta.18 to 1.2.12",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 255), @as(u8, 1), @as(u8, 3) ],
        shape: .RequireFactoryPrefersRequire,
        text: "(x) => typeof require < \"u\" ? require : typeof Proxy < \"u\" ? new Proxy(x, {\nget: (a, b) => (typeof require < \"u\" ? require : a)[b]\n}) : x",
        references: EMPTY_REFS[0..0],
        origin: "esbuild 0.15 to 0.28; bun 1.2.23 to 1.4.2",
    },
    PublishedFunction{
        signature: [ @as(u8, 4), @as(u8, 2), @as(u8, 1), @as(u8, 4) ],
        shape: .CopyPropertiesDefinesGettersForOwnNamesTheTargetLacks,
        text: "(to, from, except, desc) => {\nif (from && typeof from === \"object\" || typeof from === \"function\") {\nfor (let key of __getOwnPropNames(from))\nif (!__hasOwnProp.call(to, key) && key !== except)\n__defProp(to, key, { get: () => from[key], enumerable: !(desc = __getOwnPropDesc(from, key)) || desc.enumerable });\n}\nreturn to;\n}",
        references: REFS_123[0..],
        origin: "esbuild 0.21",
    },
    PublishedFunction{
        signature: [ @as(u8, 4), @as(u8, 2), @as(u8, 1), @as(u8, 4) ],
        shape: .CopyPropertiesDefinesGettersForOwnNamesTheTargetLacks,
        text: "(to, from, except, desc) => {\nif (from && typeof from == \"object\" || typeof from == \"function\")\nfor (let key of __getOwnPropNames(from))\n!__hasOwnProp.call(to, key) && key !== except && __defProp(to, key, { get: () => from[key], enumerable: !(desc = __getOwnPropDesc(from, key)) || desc.enumerable });\nreturn to;\n}",
        references: REFS_124[0..],
        origin: "esbuild 0.21 where it shortens syntax",
    },
    PublishedFunction{
        signature: [ @as(u8, 4), @as(u8, 2), @as(u8, 1), @as(u8, 4) ],
        shape: .CopyPropertiesDefinesGettersForOwnNamesTheTargetLacks,
        text: "(to, from, except, desc) => {\nif (from && typeof from === \"object\" || typeof from === \"function\") for (var keys = __getOwnPropNames(from), i = 0, n = keys.length, key; i < n; i++) {\nkey = keys[i];\nif (!__hasOwnProp.call(to, key) && key !== except) __defProp(to, key, {\nget: ((k) => from[k]).bind(null, key),\nenumerable: !(desc = __getOwnPropDesc(from, key)) || desc.enumerable\n});\n}\nreturn to;\n}",
        references: REFS_125[0..],
        origin: "rolldown 1.2",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 255), @as(u8, 1), @as(u8, 1) ],
        shape: .ToCommonJsCopiesOntoNewMarkedObject,
        text: "(mod) => __copyProps(__defProp({}, \"__esModule\", { value: true }), mod)",
        references: REFS_126[0..],
        origin: "esbuild 0.21",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 255), @as(u8, 1), @as(u8, 4) ],
        shape: .ToEsModuleShowsUnmarkedValueAsDefault,
        text: "(mod, isNodeMode, target) => (target = mod != null ? __create(__getProtoOf(mod)) : {}, __copyProps(\nisNodeMode || !mod || !mod.__esModule ? __defProp(target, \"default\", { value: mod, enumerable: true }) : target,\nmod\n))",
        references: REFS_127[0..],
        origin: "esbuild 0.21; rolldown 1.0",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 255), @as(u8, 1), @as(u8, 4) ],
        shape: .ToEsModuleShowsValueWithoutDefaultAsDefault,
        text: "(mod, isNodeMode, target) => (target = mod != null ? __create(__getProtoOf(mod)) : {}, __copyProps(isNodeMode || !mod || !mod.__esModule || !__hasOwnProp.call(mod, \"default\") ? __defProp(target, \"default\", {\nvalue: mod,\nenumerable: true\n}) : target, mod))",
        references: REFS_128[0..],
        origin: "rolldown 1.2",
    },
    PublishedFunction{
        signature: [ @as(u8, 3), @as(u8, 255), @as(u8, 1), @as(u8, 4) ],
        shape: .ReExportCopiesAllButDefault,
        text: "(target, mod, secondTarget) => (__copyProps(target, mod, \"default\"), secondTarget && __copyProps(secondTarget, mod, \"default\"))",
        references: REFS_129[0..],
        origin: "esbuild 0.21",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 0), @as(u8, 1) ],
        shape: .SetModuleDefaultDefinesValue,
        text: "function(o, v) {\nObject.defineProperty(o, \"default\", { enumerable: true, value: v });\n}",
        references: EMPTY_REFS[0..0],
        origin: "typescript 3.9 to 6.0",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 1), @as(u8, 0), @as(u8, 1) ],
        shape: .SetModuleDefaultStoresValue,
        text: "function(o, v) {\no[\"default\"] = v;\n}",
        references: EMPTY_REFS[0..0],
        origin: "typescript 3.9 to 6.0",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 5), @as(u8, 0), @as(u8, 4) ],
        shape: .ImportStarAnswersMarkedValueOrBindsItsEnumerableNames,
        text: "function (mod) {\nif (mod && mod.__esModule) return mod;\nvar result = {};\nif (mod != null) for (var k in mod) if (k !== \"default\" && Object.prototype.hasOwnProperty.call(mod, k)) __createBinding(result, mod, k);\n__setModuleDefault(result, mod);\nreturn result;\n}",
        references: REFS_132[0..],
        origin: "typescript 4.0 to 5.6",
    },
    PublishedFunction{
        signature: [ @as(u8, 0), @as(u8, 2), @as(u8, 0), @as(u8, 2) ],
        shape: .ImportStarAnswersMarkedValueOrBindsItsOwnNames,
        text: "function () {\nvar ownKeys = function(o) {\nownKeys = Object.getOwnPropertyNames || function (o) {\nvar ar = [];\nfor (var k in o) if (Object.prototype.hasOwnProperty.call(o, k)) ar[ar.length] = k;\nreturn ar;\n};\nreturn ownKeys(o);\n};\nreturn function (mod) {\nif (mod && mod.__esModule) return mod;\nvar result = {};\nif (mod != null) for (var k = ownKeys(mod), i = 0; i < k.length; i++) if (k[i] !== \"default\") __createBinding(result, mod, k[i]);\n__setModuleDefault(result, mod);\nreturn result;\n};\n}",
        references: REFS_133[0..],
        origin: "typescript 5.7 to 6.0",
    },
    PublishedFunction{
        signature: [ @as(u8, 0), @as(u8, 4), @as(u8, 0), @as(u8, 4) ],
        shape: .WildcardCacheReturnsMap,
        text: "function _getRequireWildcardCache() {\nif (typeof WeakMap !== \"function\") return null;\nvar cache = new WeakMap();\n_getRequireWildcardCache = function () {\nreturn cache;\n};\nreturn cache;\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.4 to 7.13",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 4), @as(u8, 0), @as(u8, 4) ],
        shape: .WildcardCacheReturnsMap,
        text: "function _getRequireWildcardCache(nodeInterop) {\nif (typeof WeakMap !== \"function\") return null;\nvar cacheBabelInterop = new WeakMap();\nvar cacheNodeInterop = new WeakMap();\nreturn (_getRequireWildcardCache = function (nodeInterop) {\nreturn nodeInterop ? cacheNodeInterop : cacheBabelInterop;\n})(nodeInterop);\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.14 to 7.23; swc 1.2.206 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 3), @as(u8, 0), @as(u8, 4) ],
        shape: .WildcardCacheReturnsMap,
        text: "function _getRequireWildcardCache(e) {\nif (\"function\" != typeof WeakMap) return null;\nvar r = new WeakMap(), t = new WeakMap();\nreturn (_getRequireWildcardCache = function (e) {\nreturn e ? t : r;\n})(e);\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.24 to 7.26",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 1), @as(u8, 0), @as(u8, 4) ],
        shape: .ImportStarMarkedOrCopied,
        text: "function _interopRequireWildcard(obj) {\nif (obj && obj.__esModule) {\nreturn obj;\n} else {\nvar newObj = {};\nif (obj != null) {\nfor (var key in obj) {\nif (Object.prototype.hasOwnProperty.call(obj, key)) newObj[key] = obj[key];\n}\n}\nnewObj.default = obj;\nreturn newObj;\n}\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 6",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 1), @as(u8, 0), @as(u8, 4) ],
        shape: .ImportStarMarkedOrCopied,
        text: "function _interopRequireWildcard(obj) {\nif (obj && obj.__esModule) {\nreturn obj;\n} else {\nvar newObj = {};\nif (obj != null) {\nfor (var key in obj) {\nif (Object.prototype.hasOwnProperty.call(obj, key)) {\nvar desc = Object.defineProperty && Object.getOwnPropertyDescriptor ? Object.getOwnPropertyDescriptor(obj, key) : {};\nif (desc.get || desc.set) {\nObject.defineProperty(newObj, key, desc);\n} else {\nnewObj[key] = obj[key];\n}\n}\n}\n}\nnewObj.default = obj;\nreturn newObj;\n}\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.0 to 7.3",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 10), @as(u8, 0), @as(u8, 4) ],
        shape: .ImportStarMarkedOrCopied,
        text: "function _interopRequireWildcard(obj) {\nif (obj && obj.__esModule) {\nreturn obj;\n}\nif (obj === null || typeof obj !== \"object\" && typeof obj !== \"function\") {\nreturn { default: obj };\n}\nvar cache = _getRequireWildcardCache();\nif (cache && cache.has(obj)) {\nreturn cache.get(obj);\n}\nvar newObj = {};\nvar hasPropertyDescriptor = Object.defineProperty && Object.getOwnPropertyDescriptor;\nfor (var key in obj) {\nif (Object.prototype.hasOwnProperty.call(obj, key)) {\nvar desc = hasPropertyDescriptor ? Object.getOwnPropertyDescriptor(obj, key) : null;\nif (desc && (desc.get || desc.set)) {\nObject.defineProperty(newObj, key, desc);\n} else {\nnewObj[key] = obj[key];\n}\n}\n}\nnewObj.default = obj;\nif (cache) {\ncache.set(obj, newObj);\n}\nreturn newObj;\n}",
        references: REFS_139[0..],
        origin: "babel 7.4 to 7.13",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 10), @as(u8, 0), @as(u8, 4) ],
        shape: .ImportStarMarkedOrCopied,
        text: "function _interopRequireWildcard(obj, nodeInterop) {\nif (!nodeInterop && obj && obj.__esModule) {\nreturn obj;\n}\nif (obj === null || typeof obj !== \"object\" && typeof obj !== \"function\") {\nreturn { default: obj };\n}\nvar cache = _getRequireWildcardCache(nodeInterop);\nif (cache && cache.has(obj)) {\nreturn cache.get(obj);\n}\nvar newObj = {};\nvar hasPropertyDescriptor = Object.defineProperty && Object.getOwnPropertyDescriptor;\nfor (var key in obj) {\nif (key !== \"default\" && Object.prototype.hasOwnProperty.call(obj, key)) {\nvar desc = hasPropertyDescriptor ? Object.getOwnPropertyDescriptor(obj, key) : null;\nif (desc && (desc.get || desc.set)) {\nObject.defineProperty(newObj, key, desc);\n} else {\nnewObj[key] = obj[key];\n}\n}\n}\nnewObj.default = obj;\nif (cache) {\ncache.set(obj, newObj);\n}\nreturn newObj;\n}",
        references: REFS_140[0..],
        origin: "babel 7.14 to 7.22",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 10), @as(u8, 0), @as(u8, 4) ],
        shape: .ImportStarMarkedOrCopied,
        text: "function _interopRequireWildcard(obj, nodeInterop) {\nif (!nodeInterop && obj && obj.__esModule) {\nreturn obj;\n}\nif (obj === null || typeof obj !== \"object\" && typeof obj !== \"function\") {\nreturn { default: obj };\n}\nvar cache = _getRequireWildcardCache(nodeInterop);\nif (cache && cache.has(obj)) {\nreturn cache.get(obj);\n}\nvar newObj = { __proto__: null };\nvar hasPropertyDescriptor = Object.defineProperty && Object.getOwnPropertyDescriptor;\nfor (var key in obj) {\nif (key !== \"default\" && Object.prototype.hasOwnProperty.call(obj, key)) {\nvar desc = hasPropertyDescriptor ? Object.getOwnPropertyDescriptor(obj, key) : null;\nif (desc && (desc.get || desc.set)) {\nObject.defineProperty(newObj, key, desc);\n} else {\nnewObj[key] = obj[key];\n}\n}\n}\nnewObj.default = obj;\nif (cache) {\ncache.set(obj, newObj);\n}\nreturn newObj;\n}",
        references: REFS_141[0..],
        origin: "babel 7.23; swc 1.3.80 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 7), @as(u8, 0), @as(u8, 4) ],
        shape: .ImportStarMarkedOrCopied,
        text: "function _interopRequireWildcard(e, r) {\nif (!r && e && e.__esModule) return e;\nif (null === e || \"object\" != typeof e && \"function\" != typeof e) return { default: e };\nvar t = _getRequireWildcardCache(r);\nif (t && t.has(e)) return t.get(e);\nvar n = { __proto__: null }, a = Object.defineProperty && Object.getOwnPropertyDescriptor;\nfor (var u in e) if (\"default\" !== u && {}.hasOwnProperty.call(e, u)) {\nvar i = a ? Object.getOwnPropertyDescriptor(e, u) : null;\ni && (i.get || i.set) ? Object.defineProperty(n, u, i) : n[u] = e[u];\n}\nreturn n.default = e, t && t.set(e, n), n;\n}",
        references: REFS_142[0..],
        origin: "babel 7.24 to 7.26",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 5), @as(u8, 0), @as(u8, 4) ],
        shape: .ImportStarMarkedOrCopied,
        text: "function _interopNamespace(e) {\nif (e && e.__esModule) return e;\nvar n = Object.create(null);\nif (e) {\nObject.keys(e).forEach(function (k) {\nif (k !== 'default') {\nvar d = Object.getOwnPropertyDescriptor(e, k);\nObject.defineProperty(n, k, d.get ? d : {\nenumerable: true,\nget: function () { return e[k]; }\n});\n}\n});\n}\nn[\"default\"] = e;\nreturn Object.freeze(n);\n}",
        references: EMPTY_REFS[0..0],
        origin: "rollup 2 and after",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 4), @as(u8, 0), @as(u8, 4) ],
        shape: .WildcardCacheReturnsMap,
        text: "function _getRequireWildcardCache(nodeInterop) {\nif (typeof WeakMap !== \"function\") return null;\nvar cacheBabelInterop = new WeakMap();\nvar cacheNodeInterop = new WeakMap();\nreturn (_getRequireWildcardCache = function _getRequireWildcardCache(nodeInterop) {\nreturn nodeInterop ? cacheNodeInterop : cacheBabelInterop;\n})(nodeInterop);\n}",
        references: EMPTY_REFS[0..0],
        origin: "babel 7.14 to 7.23, where function names are transformed",
    },
    PublishedFunction{
        signature: [ @as(u8, 2), @as(u8, 10), @as(u8, 0), @as(u8, 4) ],
        shape: .ImportStarMarkedOrCopied,
        text: "function _interopRequireWildcard(obj, nodeInterop) {\nif (!nodeInterop && obj && obj.__esModule) {\nreturn obj;\n}\nif (obj === null || _typeof(obj) !== \"object\" && typeof obj !== \"function\") {\nreturn { \"default\": obj };\n}\nvar cache = _getRequireWildcardCache(nodeInterop);\nif (cache && cache.has(obj)) {\nreturn cache.get(obj);\n}\nvar newObj = {};\nvar hasPropertyDescriptor = Object.defineProperty && Object.getOwnPropertyDescriptor;\nfor (var key in obj) {\nif (key !== \"default\" && Object.prototype.hasOwnProperty.call(obj, key)) {\nvar desc = hasPropertyDescriptor ? Object.getOwnPropertyDescriptor(obj, key) : null;\nif (desc && (desc.get || desc.set)) {\nObject.defineProperty(newObj, key, desc);\n} else {\nnewObj[key] = obj[key];\n}\n}\n}\nnewObj[\"default\"] = obj;\nif (cache) {\ncache.set(obj, newObj);\n}\nreturn newObj;\n}",
        references: REFS_145[0..],
        origin: "babel 7.14 to 7.23, where typeof is transformed",
    },
    PublishedFunction{
        signature: [ @as(u8, 1), @as(u8, 1), @as(u8, 0), @as(u8, 3) ],
        shape: .ImportDefaultAnswersMarkedValueOrWrapsIt,
        text: "function (mod) {\nreturn (mod && mod.__esModule) ? mod : { \"default\": mod };\n}",
        references: EMPTY_REFS[0..0],
        origin: "typescript 2.7 to 6.0",
    },
];

pub fn published_functions(): []const PublishedFunction {
    return PUBLISHED_FUNCTIONS[0..];
}
