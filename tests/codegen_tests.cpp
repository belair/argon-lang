#include "swanc/codegen/CodeGenerator.hpp"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <string>
#include <utility>

#ifndef SWAN_COMPILER_PATH
#define SWAN_COMPILER_PATH "clang"
#endif

int main() {
    swanc::ir::Module module;
    swanc::ir::Function function;
    function.symbol = 1;
    function.name = "main";
    function.sourceFile = "generated-main.swan";
    function.returnType = {swanc::ir::TypeKind::Void, "void"};

    swanc::ir::BasicBlock entry;
    entry.id = 1;
    entry.name = "entry";

    swanc::ir::Instruction allocation;
    allocation.opcode = swanc::ir::Opcode::Allocate;
    allocation.result = 1;
    allocation.type = {swanc::ir::TypeKind::Pointer, "ptr"};
    allocation.text = "local";
    allocation.symbol = 0;
    entry.instructions.push_back(allocation);

    swanc::ir::Instruction initial;
    initial.opcode = swanc::ir::Opcode::Constant;
    initial.result = 2;
    initial.type = {swanc::ir::TypeKind::Int, "i64"};
    initial.text = "42";
    entry.instructions.push_back(initial);

    swanc::ir::Instruction store;
    store.opcode = swanc::ir::Opcode::Store;
    store.type = {swanc::ir::TypeKind::Void, "void"};
    store.operands = {1, 2};
    store.symbol = 0;
    entry.instructions.push_back(store);

    swanc::ir::Instruction load;
    load.opcode = swanc::ir::Opcode::Load;
    load.result = 3;
    load.type = {swanc::ir::TypeKind::Unknown, "unknown"};
    load.operands = {1};
    load.symbol = 0;
    entry.instructions.push_back(load);

    swanc::ir::Instruction secondField;
    secondField.opcode = swanc::ir::Opcode::Constant;
    secondField.result = 4;
    secondField.type = {swanc::ir::TypeKind::String, "string"};
    secondField.text = "\"Swan\"";
    entry.instructions.push_back(secondField);

    swanc::ir::Instruction controlString;
    controlString.opcode = swanc::ir::Opcode::Constant;
    controlString.result = 11;
    controlString.type = {swanc::ir::TypeKind::String, "string"};
    controlString.text = std::string("\"") + static_cast<char>(1) + "A\"";
    entry.instructions.push_back(controlString);

    swanc::ir::Instruction concatRight;
    concatRight.opcode = swanc::ir::Opcode::Constant;
    concatRight.result = 13;
    concatRight.type = {swanc::ir::TypeKind::String, "string"};
    concatRight.text = "\"Compiler\"";
    entry.instructions.push_back(concatRight);

    swanc::ir::Instruction concatenate;
    concatenate.opcode = swanc::ir::Opcode::Binary;
    concatenate.result = 14;
    concatenate.type = {swanc::ir::TypeKind::String, "string"};
    concatenate.operands = {4, 13};
    concatenate.text = "+";
    entry.instructions.push_back(concatenate);

    swanc::ir::Instruction compareStrings;
    compareStrings.opcode = swanc::ir::Opcode::Binary;
    compareStrings.result = 15;
    compareStrings.type = {swanc::ir::TypeKind::Bool, "bool"};
    compareStrings.operands = {4, 13};
    compareStrings.text = "==";
    entry.instructions.push_back(compareStrings);

    swanc::ir::Instruction stringIndex;
    stringIndex.opcode = swanc::ir::Opcode::Constant;
    stringIndex.result = 16;
    stringIndex.type = {swanc::ir::TypeKind::Int, "i64"};
    stringIndex.text = "1";
    entry.instructions.push_back(stringIndex);

    swanc::ir::Instruction indexedCharacter;
    indexedCharacter.opcode = swanc::ir::Opcode::GetIndex;
    indexedCharacter.result = 17;
    indexedCharacter.type = {swanc::ir::TypeKind::String, "string"};
    indexedCharacter.operands = {4, 16};
    entry.instructions.push_back(indexedCharacter);

    swanc::ir::TypeDeclaration direction;
    direction.symbol = 40;
    direction.name = "Direction";
    direction.kind = "enum";
    direction.members.push_back({41, "North", {swanc::ir::TypeKind::Unknown, "unknown"}});
    direction.members.push_back({42, "South", {swanc::ir::TypeKind::Unknown, "unknown"}});
    module.types.push_back(direction);

    swanc::ir::Instruction enumValue;
    enumValue.opcode = swanc::ir::Opcode::Constant;
    enumValue.result = 12;
    enumValue.type = {swanc::ir::TypeKind::Enum, "Direction"};
    enumValue.text = "1";
    entry.instructions.push_back(enumValue);

    swanc::ir::TypeDeclaration outcome;
    outcome.symbol = 50;
    outcome.name = "Outcome";
    outcome.kind = "enum";
    swanc::ir::TypeMember someVariant;
    someVariant.symbol = 51;
    someVariant.name = "Some";
    someVariant.payloadNames = {"value"};
    someVariant.payloadTypes = {{swanc::ir::TypeKind::Int, "i64"}};
    outcome.members.push_back(someVariant);
    swanc::ir::TypeMember noneVariant;
    noneVariant.symbol = 52;
    noneVariant.name = "None";
    outcome.members.push_back(noneVariant);
    module.types.push_back(outcome);

    swanc::ir::TypeDeclaration player;
    player.symbol = 20;
    player.name = "Player";
    player.kind = "struct";
    player.members.push_back({21, "score", {swanc::ir::TypeKind::Int, "i64"}});
    player.members.push_back({22, "switch", {swanc::ir::TypeKind::String, "string"}});
    module.types.push_back(player);

    swanc::ir::Instruction construct;
    construct.opcode = swanc::ir::Opcode::Call;
    construct.result = 5;
    construct.type = {swanc::ir::TypeKind::Unknown, "unknown"};
    construct.operands = {2, 4};
    construct.text = "Player";
    construct.symbol = 20;
    entry.instructions.push_back(construct);

    swanc::ir::Instruction getScore;
    getScore.opcode = swanc::ir::Opcode::GetMember;
    getScore.result = 6;
    getScore.type = {swanc::ir::TypeKind::Unknown, "unknown"};
    getScore.operands = {5};
    getScore.text = "score";
    entry.instructions.push_back(getScore);

    swanc::ir::Instruction aggregateAllocation;
    aggregateAllocation.opcode = swanc::ir::Opcode::Allocate;
    aggregateAllocation.result = 9;
    aggregateAllocation.type = {swanc::ir::TypeKind::Pointer, "ptr"};
    aggregateAllocation.symbol = 1;
    entry.instructions.push_back(aggregateAllocation);

    swanc::ir::Instruction aggregateStore;
    aggregateStore.opcode = swanc::ir::Opcode::Store;
    aggregateStore.type = {swanc::ir::TypeKind::Void, "void"};
    aggregateStore.operands = {9, 5};
    aggregateStore.symbol = 1;
    entry.instructions.push_back(aggregateStore);

    swanc::ir::Instruction aggregateLoad;
    aggregateLoad.opcode = swanc::ir::Opcode::Load;
    aggregateLoad.result = 10;
    aggregateLoad.type = {swanc::ir::TypeKind::Unknown, "unknown"};
    aggregateLoad.operands = {9};
    aggregateLoad.symbol = 1;
    entry.instructions.push_back(aggregateLoad);

    swanc::ir::Instruction setScore;
    setScore.opcode = swanc::ir::Opcode::SetMember;
    setScore.type = {swanc::ir::TypeKind::Void, "void"};
    setScore.operands = {10, 2};
    setScore.text = "score";
    entry.instructions.push_back(setScore);

    entry.terminator.kind = swanc::ir::Terminator::Kind::Return;
    function.blocks.push_back(entry);
    swanc::semantic::SymbolInfo local;
    local.id = 0;
    local.name = "local";
    local.declaredType = "Int";
    module.symbols.push_back(local);
    swanc::semantic::SymbolInfo playerLocal;
    playerLocal.id = 1;
    playerLocal.name = "player";
    playerLocal.declaredType = "Player";
    module.symbols.push_back(playerLocal);
    module.functions.push_back(function);

    swanc::ir::Function helper;
    helper.symbol = 30;
    helper.name = "identity";
    helper.returnType = {swanc::ir::TypeKind::Int, "i64"};
    swanc::ir::Parameter parameter;
    parameter.value = 1;
    parameter.name = "value";
    parameter.type = {swanc::ir::TypeKind::Int, "i64"};
    helper.parameters.push_back(parameter);
    swanc::ir::BasicBlock helperEntry;
    helperEntry.id = 1;
    helperEntry.name = "entry";
    helperEntry.terminator.kind = swanc::ir::Terminator::Kind::Return;
    helperEntry.terminator.value = 1;
    helper.blocks.push_back(helperEntry);
    module.functions.push_back(helper);

    swanc::semantic::SymbolInfo callbackSymbol;
    callbackSymbol.id = 2;
    callbackSymbol.name = "callback";
    callbackSymbol.declaredType = "function";
    module.symbols.push_back(callbackSymbol);

    swanc::ir::Function capturingFunction;
    capturingFunction.symbol = 60;
    capturingFunction.name = "capturing";
    capturingFunction.returnType = {swanc::ir::TypeKind::Int, "i64"};
    swanc::ir::Parameter capture;
    capture.symbol = 0;
    capture.name = "local";
    capture.type = {swanc::ir::TypeKind::Int, "i64"};
    capturingFunction.captures.push_back(capture);
    swanc::ir::BasicBlock captureEntry;
    captureEntry.id = 1;
    captureEntry.name = "entry";
    swanc::ir::Instruction captureAllocation;
    captureAllocation.opcode = swanc::ir::Opcode::Allocate;
    captureAllocation.result = 1;
    captureAllocation.type = {swanc::ir::TypeKind::Pointer, "ptr"};
    captureAllocation.symbol = 0;
    captureEntry.instructions.push_back(captureAllocation);
    swanc::ir::Instruction captureLoad;
    captureLoad.opcode = swanc::ir::Opcode::Load;
    captureLoad.result = 2;
    captureLoad.type = {swanc::ir::TypeKind::Int, "i64"};
    captureLoad.operands = {1};
    captureLoad.symbol = 0;
    captureEntry.instructions.push_back(captureLoad);
    captureEntry.terminator.kind = swanc::ir::Terminator::Kind::Return;
    captureEntry.terminator.value = 2;
    capturingFunction.blocks.push_back(captureEntry);
    module.functions.push_back(capturingFunction);

    swanc::semantic::SymbolInfo asyncFunctionSymbol;
    asyncFunctionSymbol.id = 70;
    asyncFunctionSymbol.name = "asyncCompute";
    asyncFunctionSymbol.kind = swanc::semantic::SymbolKind::Function;
    module.symbols.push_back(asyncFunctionSymbol);

    swanc::ir::Function asyncCompute;
    asyncCompute.symbol = 70;
    asyncCompute.name = "asyncCompute";
    asyncCompute.isAsync = true;
    asyncCompute.returnType = {swanc::ir::TypeKind::Task, "int"};
    swanc::ir::BasicBlock asyncEntry;
    asyncEntry.id = 1;
    asyncEntry.name = "entry";
    swanc::ir::Instruction asyncValue;
    asyncValue.opcode = swanc::ir::Opcode::Constant;
    asyncValue.result = 1;
    asyncValue.type = {swanc::ir::TypeKind::Int, "i64"};
    asyncValue.text = "42";
    asyncEntry.instructions.push_back(asyncValue);
    swanc::ir::Instruction taskCreate;
    taskCreate.opcode = swanc::ir::Opcode::TaskConstruct;
    taskCreate.result = 2;
    taskCreate.type = {swanc::ir::TypeKind::Task, "int"};
    taskCreate.operands = {1};
    asyncEntry.instructions.push_back(taskCreate);
    asyncEntry.terminator.kind = swanc::ir::Terminator::Kind::Return;
    asyncEntry.terminator.value = 2;
    asyncCompute.blocks.push_back(asyncEntry);
    module.functions.push_back(asyncCompute);

    swanc::semantic::SymbolInfo dynamicFunctionSymbol;
    dynamicFunctionSymbol.id = 71;
    dynamicFunctionSymbol.name = "dynamicApply";
    dynamicFunctionSymbol.kind = swanc::semantic::SymbolKind::Function;
    module.symbols.push_back(dynamicFunctionSymbol);
    swanc::semantic::SymbolInfo callbackParameterSymbol;
    callbackParameterSymbol.id = 72;
    callbackParameterSymbol.name = "callback";
    callbackParameterSymbol.kind = swanc::semantic::SymbolKind::Parameter;
    callbackParameterSymbol.declaredType = "Function<int,int>";
    module.symbols.push_back(callbackParameterSymbol);
    swanc::semantic::SymbolInfo valueParameterSymbol;
    valueParameterSymbol.id = 73;
    valueParameterSymbol.name = "value";
    valueParameterSymbol.kind = swanc::semantic::SymbolKind::Parameter;
    valueParameterSymbol.declaredType = "int";
    module.symbols.push_back(valueParameterSymbol);

    swanc::ir::Function dynamicApply;
    dynamicApply.symbol = 71;
    dynamicApply.name = "dynamicApply";
    dynamicApply.returnType = {swanc::ir::TypeKind::Int, "i64"};
    swanc::ir::Parameter callbackParameter;
    callbackParameter.value = 1;
    callbackParameter.symbol = 72;
    callbackParameter.name = "callback";
    callbackParameter.type = {
        swanc::ir::TypeKind::Pointer,
        "Function<int,int>"
    };
    dynamicApply.parameters.push_back(callbackParameter);
    swanc::ir::Parameter valueParameter;
    valueParameter.value = 2;
    valueParameter.symbol = 73;
    valueParameter.name = "value";
    valueParameter.type = {swanc::ir::TypeKind::Int, "i64"};
    dynamicApply.parameters.push_back(valueParameter);
    swanc::ir::BasicBlock dynamicEntry;
    dynamicEntry.id = 1;
    dynamicEntry.name = "entry";
    swanc::ir::Instruction dynamicInvoke;
    dynamicInvoke.opcode = swanc::ir::Opcode::IndirectCall;
    dynamicInvoke.result = 3;
    dynamicInvoke.type = {swanc::ir::TypeKind::Int, "i64"};
    dynamicInvoke.operands = {1, 2};
    dynamicEntry.instructions.push_back(dynamicInvoke);
    dynamicEntry.terminator.kind = swanc::ir::Terminator::Kind::Return;
    dynamicEntry.terminator.value = 3;
    dynamicApply.blocks.push_back(dynamicEntry);
    module.functions.push_back(dynamicApply);

    swanc::ir::Instruction functionReference;
    functionReference.opcode = swanc::ir::Opcode::FunctionReference;
    functionReference.result = 7;
    functionReference.type = {swanc::ir::TypeKind::Pointer, "function"};
    functionReference.symbol = 30;
    module.functions.front().blocks.front().instructions.push_back(functionReference);

    swanc::ir::Instruction indirectCall;
    indirectCall.opcode = swanc::ir::Opcode::IndirectCall;
    indirectCall.result = 8;
    indirectCall.type = {swanc::ir::TypeKind::Unknown, "unknown"};
    indirectCall.operands = {7, 2};
    module.functions.front().blocks.front().instructions.push_back(indirectCall);

    swanc::ir::Instruction callbackAllocation;
    callbackAllocation.opcode = swanc::ir::Opcode::Allocate;
    callbackAllocation.result = 38;
    callbackAllocation.type = {swanc::ir::TypeKind::Pointer, "ptr"};
    callbackAllocation.symbol = 2;
    module.functions.front().blocks.front().instructions.push_back(callbackAllocation);

    swanc::ir::Instruction capturingReference;
    capturingReference.opcode = swanc::ir::Opcode::FunctionReference;
    capturingReference.result = 37;
    capturingReference.type = {swanc::ir::TypeKind::Pointer, "function"};
    capturingReference.symbol = 60;
    module.functions.front().blocks.front().instructions.push_back(capturingReference);

    swanc::ir::Instruction callbackStore;
    callbackStore.opcode = swanc::ir::Opcode::Store;
    callbackStore.type = {swanc::ir::TypeKind::Void, "void"};
    callbackStore.operands = {38, 37};
    callbackStore.symbol = 2;
    module.functions.front().blocks.front().instructions.push_back(callbackStore);

    swanc::ir::Instruction callbackLoad;
    callbackLoad.opcode = swanc::ir::Opcode::Load;
    callbackLoad.result = 39;
    callbackLoad.type = {swanc::ir::TypeKind::Unknown, "unknown"};
    callbackLoad.operands = {38};
    callbackLoad.symbol = 2;
    module.functions.front().blocks.front().instructions.push_back(callbackLoad);

    swanc::ir::Instruction capturedIndirectCall;
    capturedIndirectCall.opcode = swanc::ir::Opcode::IndirectCall;
    capturedIndirectCall.result = 40;
    capturedIndirectCall.type = {swanc::ir::TypeKind::Int, "i64"};
    capturedIndirectCall.operands = {39};
    module.functions.front().blocks.front().instructions.push_back(capturedIndirectCall);

    swanc::ir::Instruction capturedDirectCall;
    capturedDirectCall.opcode = swanc::ir::Opcode::Call;
    capturedDirectCall.result = 41;
    capturedDirectCall.type = {swanc::ir::TypeKind::Int, "i64"};
    capturedDirectCall.symbol = 60;
    module.functions.front().blocks.front().instructions.push_back(capturedDirectCall);

    swanc::ir::Instruction asyncCall;
    asyncCall.opcode = swanc::ir::Opcode::Call;
    asyncCall.result = 42;
    asyncCall.type = {swanc::ir::TypeKind::Task, "int"};
    asyncCall.symbol = 70;
    module.functions.front().blocks.front().instructions.push_back(asyncCall);

    swanc::ir::Instruction asyncGet;
    asyncGet.opcode = swanc::ir::Opcode::TaskGet;
    asyncGet.result = 43;
    asyncGet.type = {swanc::ir::TypeKind::Int, "i64"};
    asyncGet.operands = {42};
    module.functions.front().blocks.front().instructions.push_back(asyncGet);

    swanc::ir::Instruction arrayFirst;
    arrayFirst.opcode = swanc::ir::Opcode::Constant;
    arrayFirst.result = 25;
    arrayFirst.type = {swanc::ir::TypeKind::Int, "i64"};
    arrayFirst.text = "1";
    module.functions.front().blocks.front().instructions.push_back(arrayFirst);

    swanc::ir::Instruction arraySecond;
    arraySecond.opcode = swanc::ir::Opcode::Constant;
    arraySecond.result = 26;
    arraySecond.type = {swanc::ir::TypeKind::Int, "i64"};
    arraySecond.text = "2";
    module.functions.front().blocks.front().instructions.push_back(arraySecond);

    swanc::ir::Instruction arrayConstruct;
    arrayConstruct.opcode = swanc::ir::Opcode::ArrayConstruct;
    arrayConstruct.result = 27;
    arrayConstruct.type = {swanc::ir::TypeKind::Array, "i64"};
    arrayConstruct.operands = {25, 26};
    module.functions.front().blocks.front().instructions.push_back(arrayConstruct);

    swanc::ir::Instruction arrayIndex;
    arrayIndex.opcode = swanc::ir::Opcode::Constant;
    arrayIndex.result = 28;
    arrayIndex.type = {swanc::ir::TypeKind::Int, "i64"};
    arrayIndex.text = "1";
    module.functions.front().blocks.front().instructions.push_back(arrayIndex);

    swanc::ir::Instruction arrayRead;
    arrayRead.opcode = swanc::ir::Opcode::GetIndex;
    arrayRead.result = 29;
    arrayRead.type = {swanc::ir::TypeKind::Int, "i64"};
    arrayRead.operands = {27, 28};
    module.functions.front().blocks.front().instructions.push_back(arrayRead);

    swanc::ir::Instruction arrayWrite;
    arrayWrite.opcode = swanc::ir::Opcode::SetIndex;
    arrayWrite.type = {swanc::ir::TypeKind::Void, "void"};
    arrayWrite.operands = {27, 28, 25};
    module.functions.front().blocks.front().instructions.push_back(arrayWrite);

    swanc::ir::Instruction arrayIterator;
    arrayIterator.opcode = swanc::ir::Opcode::IteratorBegin;
    arrayIterator.result = 30;
    arrayIterator.type = {swanc::ir::TypeKind::Iterator, "i64"};
    arrayIterator.operands = {27};
    module.functions.front().blocks.front().instructions.push_back(arrayIterator);

    swanc::ir::Instruction iteratorHasNext;
    iteratorHasNext.opcode = swanc::ir::Opcode::IteratorHasNext;
    iteratorHasNext.result = 31;
    iteratorHasNext.type = {swanc::ir::TypeKind::Bool, "bool"};
    iteratorHasNext.operands = {30};
    module.functions.front().blocks.front().instructions.push_back(iteratorHasNext);

    swanc::ir::Instruction iteratorNext;
    iteratorNext.opcode = swanc::ir::Opcode::IteratorNext;
    iteratorNext.result = 32;
    iteratorNext.type = {swanc::ir::TypeKind::Int, "i64"};
    iteratorNext.operands = {30};
    module.functions.front().blocks.front().instructions.push_back(iteratorNext);

    swanc::ir::Instruction arrayLength;
    arrayLength.opcode = swanc::ir::Opcode::GetMember;
    arrayLength.result = 33;
    arrayLength.type = {swanc::ir::TypeKind::Int, "i64"};
    arrayLength.operands = {27};
    arrayLength.text = "length";
    module.functions.front().blocks.front().instructions.push_back(arrayLength);

    swanc::ir::Instruction enumPayload;
    enumPayload.opcode = swanc::ir::Opcode::EnumConstruct;
    enumPayload.result = 34;
    enumPayload.type = {swanc::ir::TypeKind::Aggregate, "Outcome"};
    enumPayload.operands = {25};
    enumPayload.symbol = 51;
    module.functions.front().blocks.front().instructions.push_back(enumPayload);

    swanc::ir::Instruction enumEmpty;
    enumEmpty.opcode = swanc::ir::Opcode::EnumConstruct;
    enumEmpty.result = 35;
    enumEmpty.type = {swanc::ir::TypeKind::Aggregate, "Outcome"};
    enumEmpty.symbol = 52;
    module.functions.front().blocks.front().instructions.push_back(enumEmpty);

    swanc::ir::Instruction enumCompare;
    enumCompare.opcode = swanc::ir::Opcode::Binary;
    enumCompare.result = 36;
    enumCompare.type = {swanc::ir::TypeKind::Bool, "bool"};
    enumCompare.operands = {34, 35};
    enumCompare.text = "==";
    module.functions.front().blocks.front().instructions.push_back(enumCompare);

    const auto generated = swanc::codegen::CBackend{}.generate(module);
    assert(generated.ok());
    assert(!generated.source.empty());
    assert(generated.source.find("int main(void)") != std::string::npos);
    assert(generated.source.find("swan_fn_1") != std::string::npos);
    assert(generated.source.find("slot_0") != std::string::npos);
    assert(generated.source.find("malloc") == std::string::npos);
    assert(generated.source.find("struct swan_type_Player") != std::string::npos);
    assert(generated.source.find("static const int64_t swan_enum_Direction_North = 0;") != std::string::npos);
    assert(generated.source.find("static const int64_t swan_enum_Direction_South = 1;") != std::string::npos);
    assert(generated.source.find("int64_t v12 = {0};") != std::string::npos);
    assert(generated.source.find("v12 = 1;") != std::string::npos);
    assert(generated.source.find("__builtin_alloca") != std::string::npos);
    assert(generated.source.find("memcpy(v14_storage") != std::string::npos);
    assert(generated.source.find("strcmp(v4, v13) == 0") != std::string::npos);
    assert(generated.source.find("v17_storage[0] = v4[v16]") != std::string::npos);
    assert(generated.source.find("v17_storage[1] = '\\0'") != std::string::npos);
    assert(generated.source.find(".score = v2") != std::string::npos);
    assert(generated.source.find(".swan_switch_a5a87ac5b0b379b1 = v4") != std::string::npos);
    assert(generated.source.find("v11 = \"\\001A\";") != std::string::npos);
    assert(generated.source.find("v6 = v5.score") != std::string::npos);
    assert(generated.source.find("slot_1.score = v2") != std::string::npos);
    assert(generated.source.find("struct swan_closure v7 = {0};") != std::string::npos);
    assert(generated.source.find("((int64_t (*) (void *, int64_t))v7.function)(v7.environment, v2)") != std::string::npos);
    assert(generated.source.find("struct swan_array") != std::string::npos);
    assert(generated.source.find("struct swan_iterator") != std::string::npos);
    assert(generated.source.find("v27 = (struct swan_array)") != std::string::npos);
    assert(generated.source.find("v29 = *((int64_t *)v27.data + v28)") != std::string::npos);
    assert(generated.source.find("v30 = &(struct swan_iterator)") != std::string::npos);
    assert(generated.source.find("v31 = v30->index") != std::string::npos);
    assert(generated.source.find("v32 = *((int64_t *)v30->array.data") != std::string::npos);
    assert(generated.source.find("v33 = v27.length") != std::string::npos);
    assert(generated.source.find("struct swan_type_Outcome") != std::string::npos);
    assert(generated.source.find(".payload.Some = {.value = v25}") != std::string::npos);
    assert(generated.source.find("v36 = (v34.tag == v35.tag)") != std::string::npos);
    assert(generated.source.find("struct swan_closure") != std::string::npos);
    assert(generated.source.find("swan_runtime_enter_frame") != std::string::npos);
    assert(generated.source.find(
        "swan_runtime_enter_frame(swan_context, \"main\", \"generated-main.swan\",") !=
        std::string::npos);
    assert(generated.source.find("swan_runtime_safepoint") != std::string::npos);
    assert(generated.source.find("swan_runtime_consume_steps(swan_context, 1)") != std::string::npos);
    assert(generated.source.find("!swan_runtime_safepoint(swan_context)") != std::string::npos);
    assert(generated.source.find("swan_runtime_generated_main_enter_with_capabilities(0ULL)") != std::string::npos);
    assert(generated.source.find("swan_runtime_check(swan_execution_context)") != std::string::npos);
    assert(generated.source.find(
        "if (!swan_runtime_task_enter(swan_execution_context))") != std::string::npos);
    assert(generated.source.find(
        "if (swan_main_task_active) swan_runtime_task_leave(swan_execution_context)") !=
        std::string::npos);
    const auto mainStatusCheck =
        generated.source.find("swan_runtime_check(swan_execution_context)");
    const auto mainTaskLeave =
        generated.source.find("swan_runtime_task_leave(swan_execution_context)", mainStatusCheck);
    assert(mainTaskLeave != std::string::npos && mainTaskLeave > mainStatusCheck);
    assert(generated.source.find("swan_exit_code = 70") != std::string::npos);
    assert(generated.source.find("struct swan_env_60") != std::string::npos);
    assert(generated.source.find("->capture_0") != std::string::npos);
    assert(generated.source.find(".environment = &(struct swan_env_60)") != std::string::npos);
    assert(generated.source.find("v39.function") != std::string::npos);
    assert(generated.source.find("struct swan_task_int") != std::string::npos);
    assert(generated.source.find(".result = v1") != std::string::npos);
    assert(generated.source.find("if (!v42.completed) __builtin_trap()") != std::string::npos);
    assert(generated.source.find("struct swan_closure v1") != std::string::npos);
    assert(generated.source.find("v1.has_environment") != std::string::npos);
    assert(generated.source.find("((int64_t (*) (void *, int64_t))v1.function)") != std::string::npos);

    // Generated entry points receive only capabilities implied by imports.
    auto uiModule = module;
    uiModule.imports.push_back("swanui");
    const auto generatedUi = swanc::codegen::CBackend{}.generate(uiModule);
    assert(generatedUi.ok());
    assert(generatedUi.source.find(
        "swan_runtime_generated_main_enter_with_capabilities(16ULL)") != std::string::npos);

    const std::string generatedPath = "swanc_codegen_generated_test.c";
    {
        std::ofstream generatedFile(generatedPath);
        assert(generatedFile.good());
        generatedFile << generated.source;
    }
    const std::string compileCommand =
        std::string(SWAN_COMPILER_PATH) +
        " -std=c11 -Werror -fsyntax-only " + generatedPath;
    const int compileStatus = std::system(compileCommand.c_str());
    std::remove(generatedPath.c_str());
    assert(compileStatus == 0);

    // Execute generated C against a configured runtime context. A one-step
    // budget must stop the second IR instruction and unwind the generated
    // frame/task registrations before returning to the host.
    swanc::ir::Module guardedModule;
    swanc::ir::Function guardedMain;
    guardedMain.symbol = 1;
    guardedMain.name = "main";
    guardedMain.returnType = {swanc::ir::TypeKind::Int, "i64"};
    swanc::ir::BasicBlock guardedEntry;
    guardedEntry.id = 1;
    guardedEntry.name = "entry";
    swanc::ir::Instruction guardedFirst;
    guardedFirst.opcode = swanc::ir::Opcode::Constant;
    guardedFirst.result = 1;
    guardedFirst.type = {swanc::ir::TypeKind::Int, "i64"};
    guardedFirst.text = "11";
    guardedEntry.instructions.push_back(guardedFirst);
    swanc::ir::Instruction guardedSecond;
    guardedSecond.opcode = swanc::ir::Opcode::Constant;
    guardedSecond.result = 2;
    guardedSecond.type = {swanc::ir::TypeKind::Int, "i64"};
    guardedSecond.text = "22";
    guardedEntry.instructions.push_back(guardedSecond);
    guardedEntry.terminator.kind = swanc::ir::Terminator::Kind::Return;
    guardedEntry.terminator.value = 2;
    guardedMain.blocks.push_back(guardedEntry);
    guardedModule.functions.push_back(guardedMain);
    const auto guardedGenerated = swanc::codegen::CBackend{}.generate(guardedModule);
    assert(guardedGenerated.ok());

    const std::string guardedSourcePath = "swanc_codegen_runtime_guard_test.c";
    const std::string hostSourcePath = "swanc_codegen_runtime_guard_host.c";
    const std::string generatedObjectPath = "swanc_codegen_runtime_guard_generated.o";
    const std::string hostObjectPath = "swanc_codegen_runtime_guard_host.o";
    const std::string executablePath = "swanc_codegen_runtime_guard_test";
    {
        std::ofstream generatedFile(guardedSourcePath);
        assert(generatedFile.good());
        generatedFile << guardedGenerated.source;
    }
    {
        std::ofstream hostFile(hostSourcePath);
        assert(hostFile.good());
        hostFile << R"(
#include "swan/runtime.h"
extern int swan_generated_entry(void);
int main(void) {
    SwanRuntimeConfig config = {0};
    config.max_steps = 1;
    config.max_stack_depth = 1;
    SwanRuntimeContext *context = swan_runtime_create(&config);
    if (!context) return 90;
    swan_runtime_set_current(context);
    const int result = swan_generated_entry();
    SwanRuntimeError error = {0};
    const int sawStepLimit = swan_runtime_get_error(context, &error) &&
        error.kind == SWAN_RUNTIME_ERROR_STEP_LIMIT;
    swan_runtime_clear_error(context);
    SwanRuntimeMetrics metrics = {0};
    swan_runtime_get_metrics(context, &metrics);
    const int frameWasReleased =
        swan_runtime_enter_frame(context, "host_probe", NULL, 1, 1);
    if (frameWasReleased) swan_runtime_leave_frame(context);
    swan_runtime_set_current(NULL);
    swan_runtime_destroy(context);
    return result == 70 && sawStepLimit && metrics.steps_consumed == 1 &&
        frameWasReleased ? 0 : 91;
}
)";
    }
    const std::string compileGenerated =
        std::string(SWAN_COMPILER_PATH) +
        " -std=c11 -Werror -Dmain=swan_generated_entry -c " +
        guardedSourcePath + " -o " + generatedObjectPath;
    const std::string compileHost =
        std::string(SWAN_COMPILER_PATH) +
        " -std=c11 -Werror -I\"" + SWAN_RUNTIME_INCLUDE_DIR + "\" -c " +
        hostSourcePath + " -o " + hostObjectPath;
    const std::string linkCommand =
        std::string(SWAN_CXX_COMPILER_PATH) + " " + generatedObjectPath + " " +
        hostObjectPath + " \"" + SWAN_RUNTIME_LIBRARY_PATH +
        "\" -pthread -o " + executablePath;
    assert(std::system(compileGenerated.c_str()) == 0);
    assert(std::system(compileHost.c_str()) == 0);
    assert(std::system(linkCommand.c_str()) == 0);
    assert(std::system(("./" + executablePath).c_str()) == 0);
    std::remove(guardedSourcePath.c_str());
    std::remove(hostSourcePath.c_str());
    std::remove(generatedObjectPath.c_str());
    std::remove(hostObjectPath.c_str());
    std::remove(executablePath.c_str());

    // An empty module cannot become an executable because it has no entry point.
    const swanc::ir::Module empty;
    const auto missingMain = swanc::codegen::CBackend{}.generate(empty);
    assert(!missingMain.ok());
    assert(missingMain.source.empty());

    // A by-value recursive aggregate has no finite C object layout.
    auto recursiveLayout = module;
    recursiveLayout.types[2].members.push_back({
        23, "next", {swanc::ir::TypeKind::Aggregate, "Player"}
    });
    const auto recursiveResult =
        swanc::codegen::CBackend{}.generate(recursiveLayout);
    assert(!recursiveResult.ok());
    assert(recursiveResult.source.empty());
    assert(recursiveResult.diagnostics.front().message.find(
        "Recursive by-value struct layout") != std::string::npos);

    // Aggregate fields must resolve to declarations in the same module.
    auto missingAggregate = module;
    missingAggregate.types[2].members.push_back({
        24, "unknown", {swanc::ir::TypeKind::Aggregate, "MissingType"}
    });
    const auto missingAggregateResult =
        swanc::codegen::CBackend{}.generate(missingAggregate);
    assert(!missingAggregateResult.ok());
    assert(missingAggregateResult.source.empty());
    assert(missingAggregateResult.diagnostics.front().message.find(
        "undeclared aggregate type") != std::string::npos);

    // Stack-backed arrays cannot escape through a function return.
    swanc::ir::Module escapingArray;
    swanc::ir::Function arrayFactory;
    arrayFactory.symbol = 1;
    arrayFactory.name = "main";
    arrayFactory.returnType = {swanc::ir::TypeKind::Array, "int"};
    swanc::ir::BasicBlock arrayEntry;
    arrayEntry.id = 1;
    arrayEntry.name = "entry";
    swanc::ir::Instruction arrayElement;
    arrayElement.opcode = swanc::ir::Opcode::Constant;
    arrayElement.result = 1;
    arrayElement.type = {swanc::ir::TypeKind::Int, "i64"};
    arrayElement.text = "7";
    arrayEntry.instructions.push_back(arrayElement);
    swanc::ir::Instruction arrayValue;
    arrayValue.opcode = swanc::ir::Opcode::ArrayConstruct;
    arrayValue.result = 2;
    arrayValue.type = {swanc::ir::TypeKind::Array, "int"};
    arrayValue.operands = {1};
    arrayEntry.instructions.push_back(arrayValue);
    arrayEntry.terminator.kind = swanc::ir::Terminator::Kind::Return;
    arrayEntry.terminator.value = 2;
    arrayFactory.blocks.push_back(arrayEntry);
    escapingArray.functions.push_back(arrayFactory);
    const auto escapingArrayResult =
        swanc::codegen::CBackend{}.generate(escapingArray);
    assert(!escapingArrayResult.ok());
    assert(escapingArrayResult.source.empty());
    assert(escapingArrayResult.diagnostics.front().message.find(
        "stack-backed") != std::string::npos);

    swanc::ir::Module unsignedPrinting;
    swanc::ir::Function unsignedMain;
    unsignedMain.symbol = 1;
    unsignedMain.name = "main";
    unsignedMain.returnType = {swanc::ir::TypeKind::Void, "void"};
    swanc::ir::BasicBlock unsignedEntry;
    unsignedEntry.id = 1;
    unsignedEntry.name = "entry";
    swanc::ir::Instruction unsignedValue;
    unsignedValue.opcode = swanc::ir::Opcode::Constant;
    unsignedValue.result = 1;
    unsignedValue.type = {swanc::ir::TypeKind::Int, "u64"};
    unsignedValue.text = "18446744073709551615";
    unsignedEntry.instructions.push_back(unsignedValue);
    swanc::ir::Instruction printUnsigned;
    printUnsigned.opcode = swanc::ir::Opcode::Call;
    printUnsigned.type = {swanc::ir::TypeKind::Void, "void"};
    printUnsigned.operands = {1};
    printUnsigned.text = "println";
    unsignedEntry.instructions.push_back(printUnsigned);
    unsignedEntry.terminator.kind = swanc::ir::Terminator::Kind::Return;
    unsignedMain.blocks.push_back(std::move(unsignedEntry));
    unsignedPrinting.functions.push_back(std::move(unsignedMain));
    const auto unsignedC = swanc::codegen::CBackend{}.generate(unsignedPrinting);
    assert(unsignedC.ok());
    assert(unsignedC.source.find("%llu") != std::string::npos);
    assert(unsignedC.source.find("(unsigned long long)") != std::string::npos);
    assert(unsignedC.source.find("uint64_t v1") != std::string::npos);

    // The C backend lowers abort through a structured runtime panic. The
    // return guard immediately after it observes the error and unwinds.
    swanc::ir::Module panicModule;
    swanc::ir::Function panicMain;
    panicMain.symbol = 1;
    panicMain.name = "main";
    panicMain.sourceFile = "panic.swan";
    panicMain.returnType = {swanc::ir::TypeKind::Void, "void"};
    swanc::ir::BasicBlock panicEntry;
    panicEntry.id = 1;
    panicEntry.name = "entry";
    swanc::ir::Instruction panicMessage;
    panicMessage.opcode = swanc::ir::Opcode::Constant;
    panicMessage.result = 1;
    panicMessage.type = {swanc::ir::TypeKind::String, "string"};
    panicMessage.text = "\"controlled panic\"";
    panicEntry.instructions.push_back(panicMessage);
    swanc::ir::Instruction panicCall;
    panicCall.opcode = swanc::ir::Opcode::Call;
    panicCall.type = {swanc::ir::TypeKind::Void, "void"};
    panicCall.operands = {1};
    panicCall.text = "abort";
    panicCall.location.line = 42;
    panicCall.location.column = 7;
    panicEntry.instructions.push_back(panicCall);
    panicEntry.terminator.kind = swanc::ir::Terminator::Kind::Return;
    panicMain.blocks.push_back(panicEntry);
    panicModule.functions.push_back(panicMain);
    const auto panicC = swanc::codegen::CBackend{}.generate(panicModule);
    assert(panicC.ok());
    assert(panicC.source.find("__swan_panic_at(v1, 42, 7);") != std::string::npos);
    assert(panicC.source.find(
        "swan_runtime_update_frame_location(swan_context, \"panic.swan\", 42, 7)") !=
        std::string::npos);
    assert(panicC.source.find("!swan_runtime_safepoint(swan_context)") != std::string::npos);

    const std::string panicGeneratedPath = "swanc_codegen_panic_test.c";
    const std::string panicHostPath = "swanc_codegen_panic_host.c";
    const std::string panicGeneratedObject = "swanc_codegen_panic_generated.o";
    const std::string panicHostObject = "swanc_codegen_panic_host.o";
    const std::string panicExecutable = "swanc_codegen_panic_test";
    {
        std::ofstream generatedFile(panicGeneratedPath);
        assert(generatedFile.good());
        generatedFile << panicC.source;
    }
    {
        std::ofstream hostFile(panicHostPath);
        assert(hostFile.good());
        hostFile << R"(
#include "swan/runtime.h"
#include <string.h>
extern int swan_panic_entry(void);
int main(void) {
    SwanRuntimeContext *context = swan_runtime_create(NULL);
    if (!context) return 90;
    swan_runtime_set_current(context);
    const int status = swan_panic_entry();
    SwanRuntimeError error = {0};
    const int sawPanic = swan_runtime_get_error(context, &error) &&
        error.kind == SWAN_RUNTIME_ERROR_PANIC &&
        error.line == 42 && error.column == 7 &&
        error.frame_count == 1 &&
        strcmp(error.frames[0].file_name, "panic.swan") == 0;
    swan_runtime_set_current(NULL);
    swan_runtime_destroy(context);
    return status == 70 && sawPanic ? 0 : 91;
}
)";
    }
    const std::string compilePanicGenerated =
        std::string(SWAN_COMPILER_PATH) +
        " -std=c11 -Werror -Dmain=swan_panic_entry -c " +
        panicGeneratedPath + " -o " + panicGeneratedObject;
    const std::string compilePanicHost =
        std::string(SWAN_COMPILER_PATH) +
        " -std=c11 -Werror -I\"" + SWAN_RUNTIME_INCLUDE_DIR + "\" -c " +
        panicHostPath + " -o " + panicHostObject;
    const std::string linkPanic =
        std::string(SWAN_CXX_COMPILER_PATH) + " " + panicGeneratedObject + " " +
        panicHostObject + " \"" + SWAN_RUNTIME_LIBRARY_PATH +
        "\" -pthread -o " + panicExecutable;
    assert(std::system(compilePanicGenerated.c_str()) == 0);
    assert(std::system(compilePanicHost.c_str()) == 0);
    assert(std::system(linkPanic.c_str()) == 0);
    assert(std::system(("./" + panicExecutable).c_str()) == 0);
    std::remove(panicGeneratedPath.c_str());
    std::remove(panicHostPath.c_str());
    std::remove(panicGeneratedObject.c_str());
    std::remove(panicHostObject.c_str());
    std::remove(panicExecutable.c_str());

    return 0;
}
