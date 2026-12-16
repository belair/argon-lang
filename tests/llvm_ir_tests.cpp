#include "swanc/llvm/LLVMIR.hpp"
#include "swanc/pipeline/Stages.hpp"
#include <algorithm>
#include <cassert>
#include <filesystem>
#include <iostream>
#include <utility>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Constants.h>

int main() {
    using namespace swanc;
    ir::Module source;
    source.name = "llvm.ir.test";

    ir::Function main;
    main.name = "calculate";
    main.returnType = {ir::TypeKind::Int, "i64"};
    main.parameters.push_back({1, ir::InvalidSymbol, "input", {ir::TypeKind::Int, "i64"}});

    ir::BasicBlock entry;
    entry.id = 1;
    entry.name = "entry";

    ir::Instruction two;
    two.opcode = ir::Opcode::Constant;
    two.result = 2;
    two.type = {ir::TypeKind::Int, "i64"};
    two.text = "2";
    entry.instructions.push_back(two);

    ir::Instruction sum;
    sum.opcode = ir::Opcode::Binary;
    sum.result = 3;
    sum.type = {ir::TypeKind::Int, "i64"};
    sum.operands = {1, 2};
    sum.text = "+";
    entry.instructions.push_back(sum);

    entry.terminator.kind = ir::Terminator::Kind::Return;
    entry.terminator.value = 3;
    main.blocks.push_back(entry);
    source.functions.push_back(main);

    ir::Function helper;
    helper.symbol = 42;
    helper.name = "helper";
    helper.returnType = {ir::TypeKind::Int, "i64"};
    ir::BasicBlock helperEntry;
    helperEntry.id = 2;
    helperEntry.name = "entry";
    ir::Instruction seven;
    seven.opcode = ir::Opcode::Constant;
    seven.result = 4;
    seven.type = {ir::TypeKind::Int, "i64"};
    seven.text = "7";
    helperEntry.instructions.push_back(seven);

    semantic::SymbolInfo local;
    local.id = 77;
    local.kind = semantic::SymbolKind::Variable;
    local.name = "local";
    local.declaredType = "Int";
    source.symbols.push_back(local);

    ir::Instruction allocation;
    allocation.opcode = ir::Opcode::Allocate;
    allocation.result = 5;
    allocation.type = {ir::TypeKind::Pointer, "ptr"};
    allocation.text = "local";
    allocation.symbol = 77;
    helperEntry.instructions.push_back(allocation);

    ir::Instruction store;
    store.opcode = ir::Opcode::Store;
    store.operands = {5, 4};
    helperEntry.instructions.push_back(store);

    ir::Instruction load;
    load.opcode = ir::Opcode::Load;
    load.result = 6;
    load.type = {ir::TypeKind::Int, "i64"};
    load.operands = {5};
    load.symbol = 77;
    helperEntry.instructions.push_back(load);

    helperEntry.terminator.kind = ir::Terminator::Kind::Return;
    helperEntry.terminator.value = 6;
    helper.blocks.push_back(helperEntry);
    source.functions.push_back(helper);
    source.exports.push_back("helper");

    ir::TypeDeclaration color;
    color.name = "Color";
    color.kind = "enum";
    color.members.push_back({80, "Red", {ir::TypeKind::Enum, "Color"}, {}, {}});
    color.members.push_back({81, "Blue", {ir::TypeKind::Enum, "Color"}, {}, {}});
    source.types.push_back(color);

    semantic::SymbolInfo colorLocal;
    colorLocal.id = 82;
    colorLocal.kind = semantic::SymbolKind::Variable;
    colorLocal.name = "selected";
    colorLocal.declaredType = "Color";
    source.symbols.push_back(colorLocal);

    ir::Function enumRoundTrip;
    enumRoundTrip.symbol = 83;
    enumRoundTrip.name = "enum_round_trip";
    enumRoundTrip.returnType = {ir::TypeKind::Enum, "Color"};
    ir::BasicBlock enumEntry;
    enumEntry.id = 3;
    enumEntry.name = "entry";
    ir::Instruction enumSlot;
    enumSlot.opcode = ir::Opcode::Allocate;
    enumSlot.result = 7;
    enumSlot.type = {ir::TypeKind::Pointer, "ptr"};
    enumSlot.text = "selected";
    enumSlot.symbol = 82;
    enumEntry.instructions.push_back(enumSlot);
    ir::Instruction enumValue;
    enumValue.opcode = ir::Opcode::Constant;
    enumValue.result = 8;
    enumValue.type = {ir::TypeKind::Enum, "Color"};
    enumValue.text = "1";
    enumEntry.instructions.push_back(enumValue);
    ir::Instruction enumStore;
    enumStore.opcode = ir::Opcode::Store;
    enumStore.operands = {7, 8};
    enumEntry.instructions.push_back(enumStore);
    ir::Instruction enumLoad;
    enumLoad.opcode = ir::Opcode::Load;
    enumLoad.result = 9;
    enumLoad.type = {ir::TypeKind::Unknown, "unknown"};
    enumLoad.operands = {7};
    enumLoad.symbol = 82;
    enumEntry.instructions.push_back(enumLoad);
    enumEntry.terminator.kind = ir::Terminator::Kind::Return;
    enumEntry.terminator.value = 9;
    enumRoundTrip.blocks.push_back(enumEntry);
    source.functions.push_back(enumRoundTrip);
    source.exports.push_back("enum_round_trip");

    ir::TypeDeclaration point;
    point.name = "Point";
    point.kind = "struct";
    point.members.push_back({84, "x", {ir::TypeKind::Int, "i64"}, {}, {}});
    point.members.push_back({85, "y", {ir::TypeKind::Float, "f64"}, {}, {}});
    source.types.push_back(point);

    ir::Function pointAccess;
    pointAccess.symbol = 86;
    pointAccess.name = "point_x";
    pointAccess.returnType = {ir::TypeKind::Int, "i64"};
    pointAccess.parameters.push_back({10, ir::InvalidSymbol, "point",
        {ir::TypeKind::Aggregate, "Point"}});
    ir::BasicBlock pointEntry;
    pointEntry.id = 4;
    pointEntry.name = "entry";
    ir::Instruction pointX;
    pointX.opcode = ir::Opcode::GetMember;
    pointX.result = 11;
    pointX.type = {ir::TypeKind::Int, "i64"};
    pointX.operands = {10};
    pointX.text = "x";
    pointEntry.instructions.push_back(pointX);
    ir::Instruction pointY;
    pointY.opcode = ir::Opcode::Constant;
    pointY.result = 12;
    pointY.type = {ir::TypeKind::Float, "f64"};
    pointY.text = "3.5";
    pointEntry.instructions.push_back(pointY);
    ir::Instruction setPointY;
    setPointY.opcode = ir::Opcode::SetMember;
    setPointY.operands = {10, 12};
    setPointY.text = "y";
    pointEntry.instructions.push_back(setPointY);
    pointEntry.terminator.kind = ir::Terminator::Kind::Return;
    pointEntry.terminator.value = 11;
    pointAccess.blocks.push_back(pointEntry);
    source.functions.push_back(pointAccess);
    source.exports.push_back("point_x");

    std::cerr << "llvm-ir-test: base module generation\n";
    auto generated = llvm_backend::IRGenerator{}.generate(source);
    if (!generated.ok()) {
        for (const auto& diagnostic : generated.diagnostics)
            std::cerr << "llvm-ir-test: " << diagnostic.message << "\n";
    }
    assert(generated.ok());
    assert(generated.module);
    assert(generated.module->getFunction("calculate"));
    assert(generated.module->getFunction("calculate")->getEntryBlock().getTerminator());
    assert(generated.module->getFunction("helper"));
    assert(generated.module->getFunction("helper")->hasExternalLinkage());
    assert(generated.module->getFunction("enum_round_trip"));
    assert(generated.module->getFunction("enum_round_trip")->getReturnType()->isIntegerTy(32));
    assert(generated.module->getFunction("point_x"));
    assert(generated.module->getFunction("point_x")->getEntryBlock().size() >= 4);

    auto* loweredCalculate = generated.module->getFunction("calculate");
    bool sawGeneratedEnter = false;
    bool sawGeneratedLeave = false;
    bool sawGeneratedPollInterval = false;
    bool sawGeneratedBlockGuard = false;
    for (const auto& block : *loweredCalculate) {
        for (const auto& instruction : block) {
            const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
            if (!call || !call->getCalledFunction()) continue;
            const auto name = call->getCalledFunction()->getName();
            sawGeneratedEnter |= name == "swan_runtime_generated_enter";
            sawGeneratedLeave |= name == "swan_runtime_generated_leave";
            sawGeneratedPollInterval |= name == "swan_runtime_generated_poll_interval";
            if (name == "swan_runtime_generated_block_poll") {
                sawGeneratedBlockGuard = true;
                assert(call->arg_size() == 6);
            }
        }
    }
    assert(sawGeneratedEnter && sawGeneratedLeave);
    assert(sawGeneratedPollInterval && sawGeneratedBlockGuard);

    // A hot loop must execute its ordinary path in generated LLVM code and
    // reach the runtime helper only through the bounded poll branch.
    ir::Module hotLoopModule;
    ir::Function hotLoop;
    hotLoop.name = "hot_loop";
    hotLoop.returnType = {ir::TypeKind::Void, "void"};
    ir::BasicBlock hotLoopBlock;
    hotLoopBlock.id = 1;
    hotLoopBlock.name = "loop";
    ir::Instruction loopValue;
    loopValue.opcode = ir::Opcode::Constant;
    loopValue.result = 1;
    loopValue.type = {ir::TypeKind::Int, "i64"};
    loopValue.text = "1";
    hotLoopBlock.instructions.push_back(loopValue);
    hotLoopBlock.terminator.kind = ir::Terminator::Kind::Branch;
    hotLoopBlock.terminator.first = 1;
    hotLoop.blocks.push_back(hotLoopBlock);
    // An empty self-loop still needs bounded cancellation polling, but it
    // must not inflate source instruction accounting.
    ir::BasicBlock emptyLoopBlock;
    emptyLoopBlock.id = 2;
    emptyLoopBlock.name = "empty_loop";
    emptyLoopBlock.terminator.kind = ir::Terminator::Kind::Branch;
    emptyLoopBlock.terminator.first = 2;
    hotLoop.blocks.push_back(emptyLoopBlock);
    hotLoopModule.functions.push_back(hotLoop);
    hotLoopModule.exports.push_back("hot_loop");
    auto generatedHotLoop = llvm_backend::IRGenerator{}.generate(hotLoopModule);
    assert(generatedHotLoop.ok());
    auto* loweredHotLoop = generatedHotLoop.module->getFunction("hot_loop");
    assert(loweredHotLoop);
    bool sawHotLoopPollBlock = false;
    bool sawHotLoopFastBlock = false;
    bool sawGuardInsidePollBlock = false;
    bool sawGuardInsideFastBlock = false;
    bool sawSubtractionDrivenPollGuard = false;
    bool sawFastCountdownStore = false;
    bool sawNarrowPollInterval = false;
    bool sawNarrowEmptyBlockCounter = false;
    bool sawPendingStepCounter = false;
    bool sawEmptyBlockAccounting = false;
    bool sawDerivedCompletedSteps = false;
    for (const auto& block : *loweredHotLoop) {
        sawHotLoopPollBlock |= block.getName().contains(".runtime.poll");
        sawHotLoopFastBlock |= block.getName().contains(".runtime.fast");
        for (const auto& instruction : block) {
            sawEmptyBlockAccounting |=
                instruction.getName() == "swan.runtime.empty.blocks.accumulated";
            sawDerivedCompletedSteps |=
                instruction.getName() == "swan.runtime.steps.completed";
            if (block.getName() == "loop") {
                if (const auto* branch = llvm::dyn_cast<llvm::BranchInst>(&instruction);
                    branch && branch->isConditional()) {
                    const auto* compare =
                        llvm::dyn_cast<llvm::ICmpInst>(branch->getCondition());
                    const auto* zero = compare
                        ? llvm::dyn_cast<llvm::ConstantInt>(compare->getOperand(1))
                        : nullptr;
                    if (compare &&
                        compare->getPredicate() == llvm::ICmpInst::ICMP_SLE &&
                        zero && zero->isZero()) {
                        const auto* decrement =
                            llvm::dyn_cast<llvm::BinaryOperator>(compare->getOperand(0));
                        sawSubtractionDrivenPollGuard |=
                            decrement && decrement->getOpcode() == llvm::Instruction::Sub &&
                            decrement->getName() == "swan.runtime.poll.next";
                    }
                }
            }
            if (block.getName().contains(".runtime.fast")) {
                if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(&instruction))
                    sawFastCountdownStore |=
                        store->getValueOperand()->getName() == "swan.runtime.poll.next";
            }
            if (const auto* allocation = llvm::dyn_cast<llvm::AllocaInst>(&instruction)) {
                if (allocation->getName() == "swan.runtime.poll.interval")
                    sawNarrowPollInterval =
                        allocation->getAllocatedType()->isIntegerTy(32);
                if (allocation->getName() == "swan.runtime.empty.blocks")
                    sawNarrowEmptyBlockCounter =
                        allocation->getAllocatedType()->isIntegerTy(32);
                sawPendingStepCounter |=
                    allocation->getName() == "swan.runtime.pending.steps";
            }
            const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
            if (!call || !call->getCalledFunction() ||
                call->getCalledFunction()->getName() !=
                    "swan_runtime_generated_block_poll") continue;
            sawGuardInsidePollBlock |= block.getName().contains(".runtime.poll");
            sawGuardInsideFastBlock |= block.getName().contains(".runtime.fast");
        }
    }
    assert(sawHotLoopPollBlock && sawHotLoopFastBlock);
    assert(sawGuardInsidePollBlock && !sawGuardInsideFastBlock);
    assert(sawSubtractionDrivenPollGuard && sawFastCountdownStore);
    assert(sawNarrowPollInterval && sawNarrowEmptyBlockCounter);
    assert(!sawPendingStepCounter);
    assert(sawEmptyBlockAccounting && sawDerivedCompletedSteps);
    assert(llvm_backend::Optimizer::run(generatedHotLoop, 2).ready());
    auto* optimizedHotLoop = generatedHotLoop.module->getFunction("hot_loop");
    assert(optimizedHotLoop);
    for (const auto& block : *optimizedHotLoop) {
        for (const auto& instruction : block) {
            const auto* allocation = llvm::dyn_cast<llvm::AllocaInst>(&instruction);
            if (!allocation) continue;
            assert(allocation->getName() != "swan.runtime.poll.countdown");
            assert(allocation->getName() != "swan.runtime.poll.interval");
            assert(allocation->getName() != "swan.runtime.empty.blocks");
            assert(allocation->getName() != "swan.runtime.pending.steps");
        }
    }

    ir::Module entryModule;
    entryModule.imports.push_back("swanui");
    ir::Function entryMain;
    entryMain.name = "main";
    entryMain.sourceFile = "llvm-entry.swan";
    entryMain.returnType = {ir::TypeKind::Void, "void"};
    ir::BasicBlock entryMainBlock;
    entryMainBlock.id = 1;
    entryMainBlock.name = "entry";
    entryMainBlock.terminator.kind = ir::Terminator::Kind::Return;
    entryMain.blocks.push_back(entryMainBlock);
    entryModule.functions.push_back(entryMain);
    auto generatedEntry = llvm_backend::IRGenerator{}.generate(entryModule);
    assert(generatedEntry.ok());
    bool sawCapabilityAwareMainContext = false;
    bool sawDefaultMainCleanup = false;
    bool sawInferredUiCapability = false;
    bool sawSourceFilename = false;
    auto* loweredMain = generatedEntry.module->getFunction("main");
    assert(loweredMain);
    for (const auto& block : *loweredMain) {
        for (const auto& instruction : block) {
            const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
            if (!call || !call->getCalledFunction()) continue;
            const auto name = call->getCalledFunction()->getName();
            sawCapabilityAwareMainContext |=
                name == "swan_runtime_generated_main_enter_with_capabilities";
            sawDefaultMainCleanup |= name == "swan_runtime_generated_main_leave";
            if (name == "swan_runtime_generated_enter" && call->arg_size() == 5)
                sawSourceFilename |=
                    !llvm::isa<llvm::ConstantPointerNull>(call->getArgOperand(2));
            if (name == "swan_runtime_generated_main_enter_with_capabilities" &&
                call->arg_size() == 1) {
                const auto* capabilityMask =
                    llvm::dyn_cast<llvm::ConstantInt>(call->getArgOperand(0));
                sawInferredUiCapability |= capabilityMask &&
                    capabilityMask->getZExtValue() == 16ULL;
            }
        }
    }
    assert(sawCapabilityAwareMainContext && sawDefaultMainCleanup && sawInferredUiCapability && sawSourceFilename);

    auto defaultDenyModule = entryModule;
    defaultDenyModule.imports.clear();
    auto defaultDenyEntry = llvm_backend::IRGenerator{}.generate(defaultDenyModule);
    assert(defaultDenyEntry.ok());
    auto* defaultDenyMain = defaultDenyEntry.module->getFunction("main");
    assert(defaultDenyMain);
    bool sawZeroCapabilityMask = false;
    for (const auto& block : *defaultDenyMain) {
        for (const auto& instruction : block) {
            const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
            if (!call || !call->getCalledFunction() ||
                call->getCalledFunction()->getName() !=
                    "swan_runtime_generated_main_enter_with_capabilities" ||
                call->arg_size() != 1) continue;
            const auto* mask = llvm::dyn_cast<llvm::ConstantInt>(call->getArgOperand(0));
            sawZeroCapabilityMask |= mask && mask->isZero();
        }
    }
    assert(sawZeroCapabilityMask);

    ir::Module builtinSource;
    builtinSource.name = "builtin.runtime.test";
    semantic::SymbolInfo printBuiltin;
    printBuiltin.id = 0;
    printBuiltin.kind = semantic::SymbolKind::Builtin;
    printBuiltin.name = "print";
    builtinSource.symbols.push_back(printBuiltin);
    semantic::SymbolInfo abortBuiltin;
    abortBuiltin.id = 1;
    abortBuiltin.kind = semantic::SymbolKind::Builtin;
    abortBuiltin.name = "abort";
    builtinSource.symbols.push_back(abortBuiltin);

    ir::Function builtinMain;
    builtinMain.name = "main";
    builtinMain.sourceFile = "builtin.swan";
    builtinMain.returnType = {ir::TypeKind::Void, "void"};
    ir::BasicBlock builtinEntry;
    builtinEntry.id = 1;
    builtinEntry.name = "entry";
    ir::Instruction message;
    message.opcode = ir::Opcode::Constant;
    message.result = 1;
    message.type = {ir::TypeKind::String, "String"};
    message.text = "runtime";
    builtinEntry.instructions.push_back(message);
    ir::Instruction printCall;
    printCall.opcode = ir::Opcode::Call;
    printCall.type = {ir::TypeKind::Void, "void"};
    printCall.operands = {1};
    printCall.text = "print";
    printCall.symbol = 0;
    builtinEntry.instructions.push_back(printCall);
    ir::Instruction panicCall;
    panicCall.opcode = ir::Opcode::Call;
    panicCall.type = {ir::TypeKind::Void, "void"};
    panicCall.operands = {1};
    panicCall.text = "abort";
    panicCall.symbol = 1;
    panicCall.location.line = 12;
    panicCall.location.column = 8;
    builtinEntry.instructions.push_back(panicCall);
    builtinEntry.terminator.kind = ir::Terminator::Kind::Return;
    builtinEntry.terminator.location.line = 12;
    builtinEntry.terminator.location.column = 8;
    builtinMain.blocks.push_back(builtinEntry);
    builtinSource.functions.push_back(builtinMain);

    std::cerr << "llvm-ir-test: builtin generation\n";
    auto builtinGenerated = llvm_backend::IRGenerator{}.generate(builtinSource);
    assert(builtinGenerated.ok());
    assert(builtinGenerated.module->getFunction("__swan_print"));
    assert(!builtinGenerated.module->getFunction("__swan_panic"));
    auto* panicFunction = builtinGenerated.module->getFunction("__swan_panic_at");
    assert(panicFunction && !panicFunction->hasFnAttribute(llvm::Attribute::NoReturn));
    assert(panicFunction->arg_size() == 3);
    bool sawSourceAwarePanicCall = false;
    for (const auto& block : *builtinGenerated.module->getFunction("main")) {
        for (const auto& instruction : block) {
            const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
            if (!call || call->getCalledFunction() != panicFunction ||
                call->arg_size() != 3) continue;
            const auto* line = llvm::dyn_cast<llvm::ConstantInt>(call->getArgOperand(1));
            const auto* column = llvm::dyn_cast<llvm::ConstantInt>(call->getArgOperand(2));
            sawSourceAwarePanicCall = line && column &&
                line->getZExtValue() == 12 && column->getZExtValue() == 8;
        }
    }
    assert(sawSourceAwarePanicCall);
    auto* blockGuardFunction =
        builtinGenerated.module->getFunction("swan_runtime_generated_block_poll");
    assert(blockGuardFunction && blockGuardFunction->arg_size() == 6);
    bool sawReturnSourceLocation = false;
    for (const auto& block : *builtinGenerated.module->getFunction("main")) {
        for (const auto& instruction : block) {
            const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
            if (!call || call->getCalledFunction() != blockGuardFunction ||
                call->arg_size() != 6) continue;
            const auto* line = llvm::dyn_cast<llvm::ConstantInt>(call->getArgOperand(4));
            const auto* column = llvm::dyn_cast<llvm::ConstantInt>(call->getArgOperand(5));
            const bool hasFile = !llvm::isa<llvm::ConstantPointerNull>(
                call->getArgOperand(3));
            if (hasFile && line && column && line->getZExtValue() == 12 &&
                column->getZExtValue() == 8)
                sawReturnSourceLocation = true;
        }
    }
    assert(sawReturnSourceLocation);
    assert(builtinGenerated.module->getFunction("main")->getReturnType()->isIntegerTy(32));
    auto* builtinLoweredMain = builtinGenerated.module->getFunction("main");
    assert(builtinLoweredMain->getEntryBlock().getName() == "swan.runtime.entry");
    assert(builtinLoweredMain->getEntryBlock().getTerminator()->getOpcode()
           == llvm::Instruction::Br);
    bool builtinMainHasReturn = false;
    for (const auto& block : *builtinLoweredMain)
        builtinMainHasReturn |= llvm::isa<llvm::ReturnInst>(block.getTerminator());
    assert(builtinMainHasReturn);

    ir::Module arraySource;
    arraySource.name = "llvm.array.test";
    semantic::SymbolInfo lenBuiltin;
    lenBuiltin.id = 0;
    lenBuiltin.kind = semantic::SymbolKind::Builtin;
    lenBuiltin.name = "len";
    arraySource.symbols.push_back(lenBuiltin);
    ir::Function arrayMain;
    arrayMain.name = "main";
    arrayMain.returnType = {ir::TypeKind::Int, "i64"};
    ir::BasicBlock arrayEntry;
    arrayEntry.id = 1;
    arrayEntry.name = "entry";
    auto addInteger = [&](ir::ValueId id, const char* literal) {
        ir::Instruction value;
        value.opcode = ir::Opcode::Constant;
        value.result = id;
        value.type = {ir::TypeKind::Int, "i64"};
        value.text = literal;
        arrayEntry.instructions.push_back(value);
    };
    addInteger(1, "10");
    addInteger(2, "20");
    ir::Instruction arrayLiteral;
    arrayLiteral.opcode = ir::Opcode::ArrayConstruct;
    arrayLiteral.result = 3;
    arrayLiteral.type = {ir::TypeKind::Array, "i64"};
    arrayLiteral.operands = {1, 2};
    arrayEntry.instructions.push_back(arrayLiteral);
    addInteger(4, "1");
    ir::Instruction arrayRead;
    arrayRead.opcode = ir::Opcode::GetIndex;
    arrayRead.result = 5;
    arrayRead.type = {ir::TypeKind::Int, "i64"};
    arrayRead.operands = {3, 4};
    arrayEntry.instructions.push_back(arrayRead);
    addInteger(14, "0");
    ir::Instruction heapSecondArrayRead;
    heapSecondArrayRead.opcode = ir::Opcode::GetIndex;
    heapSecondArrayRead.result = 15;
    heapSecondArrayRead.type = {ir::TypeKind::Int, "i64"};
    heapSecondArrayRead.operands = {3, 14};
    arrayEntry.instructions.push_back(heapSecondArrayRead);
    addInteger(6, "30");
    ir::Instruction arrayWrite;
    arrayWrite.opcode = ir::Opcode::SetIndex;
    arrayWrite.operands = {3, 4, 6};
    arrayEntry.instructions.push_back(arrayWrite);
    ir::Instruction iteratorBegin;
    iteratorBegin.opcode = ir::Opcode::IteratorBegin;
    iteratorBegin.result = 7;
    iteratorBegin.type = {ir::TypeKind::Iterator, "i64"};
    iteratorBegin.operands = {3};
    arrayEntry.instructions.push_back(iteratorBegin);
    ir::Instruction iteratorHasNext;
    iteratorHasNext.opcode = ir::Opcode::IteratorHasNext;
    iteratorHasNext.result = 8;
    iteratorHasNext.type = {ir::TypeKind::Bool, "bool"};
    iteratorHasNext.operands = {7};
    arrayEntry.instructions.push_back(iteratorHasNext);
    ir::Instruction iteratorNext;
    iteratorNext.opcode = ir::Opcode::IteratorNext;
    iteratorNext.result = 9;
    iteratorNext.type = {ir::TypeKind::Int, "i64"};
    iteratorNext.operands = {7};
    arrayEntry.instructions.push_back(iteratorNext);
    arrayEntry.terminator.kind = ir::Terminator::Kind::Return;
    arrayEntry.terminator.value = 5;
    arrayMain.blocks.push_back(arrayEntry);
    arraySource.functions.push_back(arrayMain);

    std::cerr << "llvm-ir-test: array generation\n";
    auto arrayGenerated = llvm_backend::IRGenerator{}.generate(arraySource);
    std::cerr << "llvm-ir-test: array generated result=" << arrayGenerated.ok()
              << " diagnostics=" << arrayGenerated.diagnostics.size() << '\n';
    for (const auto& diagnostic : arrayGenerated.diagnostics)
        std::cerr << diagnostic.message << '\n';
    assert(arrayGenerated.ok());
    assert(arrayGenerated.module->getFunction("__swan_array_new"));
    auto* heapArrayLLVMFunction = arrayGenerated.module->getFunction("main");
    assert(heapArrayLLVMFunction);
    std::size_t heapArrayLengthLoads = 0;
    std::size_t heapArrayDataLoads = 0;
    std::size_t heapArrayNullChecks = 0;
    for (const auto& block : *heapArrayLLVMFunction) {
        for (const auto& instruction : block) {
            if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(&instruction)) {
                heapArrayLengthLoads += load->getName() == "array.length";
                heapArrayDataLoads += load->getName() == "array.data";
            }
            heapArrayNullChecks += instruction.getName() == "array.nonnull";
        }
    }
    assert(heapArrayLengthLoads == 1 && heapArrayDataLoads == 1);
    assert(heapArrayNullChecks == 1);

    // A nonescaping primitive literal used only for indexing is stack-backed.
    ir::Module stackArraySource;
    stackArraySource.name = "llvm.stack.array.test";
    ir::Function stackArrayFunction;
    stackArrayFunction.name = "stack_array";
    stackArrayFunction.returnType = {ir::TypeKind::Int, "i64"};
    ir::BasicBlock stackArrayEntry;
    stackArrayEntry.id = 1;
    stackArrayEntry.name = "entry";
    auto addStackInteger = [&](ir::ValueId id, const char* literal) {
        ir::Instruction value;
        value.opcode = ir::Opcode::Constant;
        value.result = id;
        value.type = {ir::TypeKind::Int, "i64"};
        value.text = literal;
        stackArrayEntry.instructions.push_back(value);
    };
    addStackInteger(1, "17");
    addStackInteger(2, "29");
    ir::Instruction stackArrayLiteral;
    stackArrayLiteral.opcode = ir::Opcode::ArrayConstruct;
    stackArrayLiteral.result = 3;
    stackArrayLiteral.type = {ir::TypeKind::Array, "Array<Int>"};
    stackArrayLiteral.operands = {1, 2};
    stackArrayEntry.instructions.push_back(stackArrayLiteral);
    ir::Instruction secondStackArrayLiteral;
    secondStackArrayLiteral.opcode = ir::Opcode::ArrayConstruct;
    secondStackArrayLiteral.result = 7;
    secondStackArrayLiteral.type = {ir::TypeKind::Array, "Array<Int>"};
    secondStackArrayLiteral.operands = {1, 2};
    stackArrayEntry.instructions.push_back(secondStackArrayLiteral);
    addStackInteger(4, "1");
    ir::Instruction stackArrayRead;
    stackArrayRead.opcode = ir::Opcode::GetIndex;
    stackArrayRead.result = 5;
    stackArrayRead.type = {ir::TypeKind::Int, "i64"};
    stackArrayRead.operands = {3, 4};
    stackArrayEntry.instructions.push_back(stackArrayRead);
    // The same array/index pair in one basic block must reuse the dominating
    // checked address instead of emitting a second bounds-check branch.
    ir::Instruction repeatedStackArrayRead;
    repeatedStackArrayRead.opcode = ir::Opcode::GetIndex;
    repeatedStackArrayRead.result = 6;
    repeatedStackArrayRead.type = {ir::TypeKind::Int, "i64"};
    repeatedStackArrayRead.operands = {3, 4};
    stackArrayEntry.instructions.push_back(repeatedStackArrayRead);
    // Two independent stack arrays with equal lengths can share the same
    // index range check, because the checked predicate depends on index/length.
    ir::Instruction secondArrayRead;
    secondArrayRead.opcode = ir::Opcode::GetIndex;
    secondArrayRead.result = 8;
    secondArrayRead.type = {ir::TypeKind::Int, "i64"};
    secondArrayRead.operands = {7, 4};
    stackArrayEntry.instructions.push_back(secondArrayRead);
    stackArrayEntry.terminator.kind = ir::Terminator::Kind::Return;
    stackArrayEntry.terminator.value = 8;
    stackArrayFunction.blocks.push_back(stackArrayEntry);
    stackArraySource.functions.push_back(stackArrayFunction);
    auto stackArrayGenerated = llvm_backend::IRGenerator{}.generate(stackArraySource);
    assert(stackArrayGenerated.ok());
    assert(!stackArrayGenerated.module->getFunction("__swan_array_new"));
    auto* stackArrayLLVMFunction = stackArrayGenerated.module->getFunction("stack_array");
    assert(stackArrayLLVMFunction);
    bool hasStackArrayHeader = false;
    bool hasStackArrayElements = false;
    for (const auto& instruction : stackArrayLLVMFunction->getEntryBlock()) {
        const auto* allocation = llvm::dyn_cast<llvm::AllocaInst>(&instruction);
        if (!allocation) continue;
        hasStackArrayHeader = hasStackArrayHeader ||
            allocation->getName() == "array.stack.header";
        hasStackArrayElements = hasStackArrayElements ||
            allocation->getName() == "array.stack.elements";
    }
    assert(!hasStackArrayHeader && hasStackArrayElements);
    std::size_t stackArrayBoundsFailureBlocks = 0;
    for (const auto& block : *stackArrayLLVMFunction)
        if (block.getName() == "stack.array.bounds.failure")
            ++stackArrayBoundsFailureBlocks;
    assert(stackArrayBoundsFailureBlocks == 1);

    // CMM may surround a local array move with ownership bookkeeping. Those
    // calls are removed only when every alias is proven local and nonescaping.
    ir::Module storedStackArraySource;
    storedStackArraySource.name = "llvm.stored.stack.array.test";
    semantic::SymbolInfo storedArraySymbol;
    storedArraySymbol.id = 30;
    storedArraySymbol.kind = semantic::SymbolKind::Variable;
    storedArraySymbol.name = "items";
    storedArraySymbol.declaredType = "Array<Int>";
    storedStackArraySource.symbols.push_back(storedArraySymbol);
    ir::Function storedStackArrayFunction;
    storedStackArrayFunction.name = "stored_stack_array";
    storedStackArrayFunction.returnType = {ir::TypeKind::Int, "i64"};
    ir::BasicBlock storedStackArrayEntry;
    storedStackArrayEntry.id = 1;
    storedStackArrayEntry.name = "entry";
    ir::Instruction storedArraySlot;
    storedArraySlot.opcode = ir::Opcode::Allocate;
    storedArraySlot.result = 1;
    storedArraySlot.type = {ir::TypeKind::Pointer, "ptr"};
    storedArraySlot.text = "items";
    storedArraySlot.symbol = 30;
    storedStackArrayEntry.instructions.push_back(storedArraySlot);
    auto addStoredArrayInteger = [&](ir::ValueId id, const char* literal) {
        ir::Instruction value;
        value.opcode = ir::Opcode::Constant;
        value.result = id;
        value.type = {ir::TypeKind::Int, "i64"};
        value.text = literal;
        storedStackArrayEntry.instructions.push_back(value);
    };
    addStoredArrayInteger(2, "31");
    addStoredArrayInteger(3, "47");
    ir::Instruction storedArrayLiteral;
    storedArrayLiteral.opcode = ir::Opcode::ArrayConstruct;
    storedArrayLiteral.result = 4;
    storedArrayLiteral.type = {ir::TypeKind::Array, "Array<Int>"};
    storedArrayLiteral.operands = {2, 3};
    storedStackArrayEntry.instructions.push_back(storedArrayLiteral);
    ir::Instruction storeStackArray;
    storeStackArray.opcode = ir::Opcode::Store;
    storeStackArray.operands = {1, 4};
    storedStackArrayEntry.instructions.push_back(storeStackArray);
    ir::Instruction loadStackArray;
    loadStackArray.opcode = ir::Opcode::Load;
    loadStackArray.result = 5;
    loadStackArray.type = {ir::TypeKind::Array, "Array<Int>"};
    loadStackArray.operands = {1};
    loadStackArray.symbol = 30;
    storedStackArrayEntry.instructions.push_back(loadStackArray);
    addStoredArrayInteger(6, "0");
    ir::Instruction readStoredArray;
    readStoredArray.opcode = ir::Opcode::GetIndex;
    readStoredArray.result = 7;
    readStoredArray.type = {ir::TypeKind::Int, "i64"};
    readStoredArray.operands = {5, 6};
    storedStackArrayEntry.instructions.push_back(readStoredArray);
    auto addOwnershipRuntime = [&](ir::SymbolId symbol, const char* name,
                                   ir::ValueId argument) {
        ir::Instruction call;
        call.opcode = ir::Opcode::Call;
        call.type = {ir::TypeKind::Void, "void"};
        call.operands = {argument};
        call.text = name;
        call.symbol = symbol;
        storedStackArrayEntry.instructions.push_back(call);
    };
    addOwnershipRuntime(31, "__swan_retain", 4);
    addOwnershipRuntime(32, "__swan_release", 4);
    addOwnershipRuntime(32, "__swan_release", 5);
    storedStackArrayEntry.terminator.kind = ir::Terminator::Kind::Return;
    storedStackArrayEntry.terminator.value = 7;
    storedStackArrayFunction.blocks.push_back(storedStackArrayEntry);
    storedStackArraySource.functions.push_back(storedStackArrayFunction);
    for (const auto& runtime : {
        std::pair<ir::SymbolId, const char*>{31, "__swan_retain"},
        std::pair<ir::SymbolId, const char*>{32, "__swan_release"}}) {
        ir::Function declaration;
        declaration.symbol = runtime.first;
        declaration.name = runtime.second;
        declaration.returnType = {ir::TypeKind::Void, "void"};
        declaration.external = true;
        declaration.parameters.push_back(
            {1, ir::InvalidSymbol, "object", {ir::TypeKind::Pointer, "ptr"}});
        storedStackArraySource.functions.push_back(declaration);
    }
    auto storedStackArrayGenerated =
        llvm_backend::IRGenerator{}.generate(storedStackArraySource);
    assert(storedStackArrayGenerated.ok());
    assert(!storedStackArrayGenerated.module->getFunction("__swan_array_new"));
    auto* storedStackLLVMFunction =
        storedStackArrayGenerated.module->getFunction("stored_stack_array");
    assert(storedStackLLVMFunction);
    for (const auto& block : *storedStackLLVMFunction) {
        for (const auto& instruction : block) {
            const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
            if (!call || !call->getCalledFunction()) continue;
            assert(call->getCalledFunction()->getName() != "__swan_retain");
            assert(call->getCalledFunction()->getName() != "__swan_release");
        }
    }

    // Primitive array construction, reads, and writes are lowered inline.
    // They must not introduce per-element runtime calls or temporary copy APIs.
    assert(!arrayGenerated.module->getFunction("__swan_array_element_ptr"));
    assert(!arrayGenerated.module->getFunction("__swan_array_get"));
    assert(!arrayGenerated.module->getFunction("__swan_array_set"));
    assert(arrayGenerated.module->getFunction("llvm.trap"));
    assert(arrayGenerated.module->getFunction("__swan_iterator_begin"));
    assert(arrayGenerated.module->getFunction("__swan_iterator_has_next"));
    assert(arrayGenerated.module->getFunction("__swan_iterator_next"));

    ir::Instruction stringElement;
    stringElement.opcode = ir::Opcode::Constant;
    stringElement.result = 10;
    stringElement.type = {ir::TypeKind::String, "string"};
    stringElement.text = "managed";
    arrayEntry.instructions.insert(arrayEntry.instructions.end() - 1, stringElement);
    ir::Instruction stringArray;
    stringArray.opcode = ir::Opcode::ArrayConstruct;
    stringArray.result = 11;
    stringArray.type = {ir::TypeKind::Array, "string"};
    stringArray.operands = {10};
    arrayEntry.instructions.insert(arrayEntry.instructions.end() - 1, stringArray);
    ir::Instruction arrayLength;
    arrayLength.opcode = ir::Opcode::Call;
    arrayLength.result = 12;
    arrayLength.type = {ir::TypeKind::Int, "i64"};
    arrayLength.operands = {3};
    arrayLength.text = "len";
    arrayLength.symbol = 0;
    arrayEntry.instructions.insert(arrayEntry.instructions.end() - 1, arrayLength);
    ir::Instruction stringLength;
    stringLength.opcode = ir::Opcode::Call;
    stringLength.result = 13;
    stringLength.type = {ir::TypeKind::Int, "i64"};
    stringLength.operands = {10};
    stringLength.text = "len";
    stringLength.symbol = 0;
    arrayEntry.instructions.insert(arrayEntry.instructions.end() - 1, stringLength);
    arrayMain.blocks.front() = arrayEntry;
    arraySource.functions.front() = arrayMain;
    std::cerr << "llvm-ir-test: pointer array generation\n";
    auto pointerArrayGenerated = llvm_backend::IRGenerator{}.generate(arraySource);
    assert(pointerArrayGenerated.ok());
    assert(pointerArrayGenerated.module->getFunction("__swan_retain"));
    assert(pointerArrayGenerated.module->getFunction("__swan_release"));
    assert(pointerArrayGenerated.module->getFunction("__swan_array_length"));
    assert(pointerArrayGenerated.module->getFunction("__swan_string_length"));

    ir::Module indirectSource;
    semantic::SymbolInfo targetSymbol;
    targetSymbol.id = 20;
    targetSymbol.kind = semantic::SymbolKind::Function;
    targetSymbol.name = "increment";
    indirectSource.symbols.push_back(targetSymbol);
    semantic::SymbolInfo functionStorageSymbol;
    functionStorageSymbol.id = 30;
    functionStorageSymbol.kind = semantic::SymbolKind::Variable;
    functionStorageSymbol.name = "callable";
    functionStorageSymbol.declaredType = "Pointer";
    indirectSource.symbols.push_back(functionStorageSymbol);
    ir::Function increment;
    increment.symbol = 20;
    increment.name = "increment";
    increment.returnType = {ir::TypeKind::Int, "i64"};
    increment.parameters.push_back({1, ir::InvalidSymbol, "value",
                                     {ir::TypeKind::Int, "i64"}});
    ir::BasicBlock incrementEntry;
    incrementEntry.id = 1;
    incrementEntry.name = "entry";
    incrementEntry.terminator.kind = ir::Terminator::Kind::Return;
    incrementEntry.terminator.value = 1;
    increment.blocks.push_back(incrementEntry);
    indirectSource.functions.push_back(increment);

    ir::Function indirectMain;
    indirectMain.name = "main";
    indirectMain.returnType = {ir::TypeKind::Int, "i64"};
    ir::BasicBlock indirectEntry;
    indirectEntry.id = 1;
    indirectEntry.name = "entry";
    ir::Instruction indirectArgument;
    indirectArgument.opcode = ir::Opcode::Constant;
    indirectArgument.result = 1;
    indirectArgument.type = {ir::TypeKind::Int, "i64"};
    indirectArgument.text = "41";
    indirectEntry.instructions.push_back(indirectArgument);
    ir::Instruction functionStorage;
    functionStorage.opcode = ir::Opcode::Allocate;
    functionStorage.result = 2;
    functionStorage.type = {ir::TypeKind::Pointer, "ptr"};
    functionStorage.text = "callable";
    functionStorage.symbol = 30;
    indirectEntry.instructions.push_back(functionStorage);
    ir::Instruction functionReference;
    functionReference.opcode = ir::Opcode::FunctionReference;
    functionReference.result = 3;
    functionReference.type = {ir::TypeKind::Pointer, "function"};
    functionReference.symbol = 20;
    functionReference.text = "increment";
    indirectEntry.instructions.push_back(functionReference);
    ir::Instruction storeFunction;
    storeFunction.opcode = ir::Opcode::Store;
    storeFunction.type = {ir::TypeKind::Void, "void"};
    storeFunction.operands = {2, 3};
    storeFunction.symbol = 30;
    indirectEntry.instructions.push_back(storeFunction);
    ir::Instruction loadFunction;
    loadFunction.opcode = ir::Opcode::Load;
    loadFunction.result = 4;
    loadFunction.type = {ir::TypeKind::Pointer, "function"};
    loadFunction.operands = {2};
    loadFunction.symbol = 30;
    indirectEntry.instructions.push_back(loadFunction);
    ir::Instruction indirectCall;
    indirectCall.opcode = ir::Opcode::IndirectCall;
    indirectCall.result = 5;
    indirectCall.type = {ir::TypeKind::Int, "i64"};
    indirectCall.operands = {4, 1};
    indirectEntry.instructions.push_back(indirectCall);
    indirectEntry.terminator.kind = ir::Terminator::Kind::Return;
    indirectEntry.terminator.value = 5;
    indirectMain.blocks.push_back(indirectEntry);
    indirectSource.functions.push_back(indirectMain);

    std::cerr << "llvm-ir-test: indirect call generation\n";
    auto indirectGenerated = llvm_backend::IRGenerator{}.generate(indirectSource);
    assert(indirectGenerated.ok());

    ir::Module stringSource;
    ir::Function stringFunction;
    stringFunction.name = "string_operations";
    stringFunction.returnType = {ir::TypeKind::Bool, "bool"};
    ir::BasicBlock stringEntry;
    stringEntry.id = 1;
    stringEntry.name = "entry";
    ir::Instruction leftString;
    leftString.opcode = ir::Opcode::Constant;
    leftString.result = 1;
    leftString.type = {ir::TypeKind::String, "string"};
    leftString.text = "swan";
    stringEntry.instructions.push_back(leftString);
    ir::Instruction rightString;
    rightString.opcode = ir::Opcode::Constant;
    rightString.result = 2;
    rightString.type = {ir::TypeKind::String, "string"};
    rightString.text = "lang";
    stringEntry.instructions.push_back(rightString);
    ir::Instruction concatenate;
    concatenate.opcode = ir::Opcode::Binary;
    concatenate.result = 3;
    concatenate.type = {ir::TypeKind::String, "string"};
    concatenate.operands = {1, 2};
    concatenate.text = "+";
    stringEntry.instructions.push_back(concatenate);
    ir::Instruction compareStrings;
    compareStrings.opcode = ir::Opcode::Binary;
    compareStrings.result = 4;
    compareStrings.type = {ir::TypeKind::Bool, "bool"};
    compareStrings.operands = {3, 1};
    compareStrings.text = "==";
    stringEntry.instructions.push_back(compareStrings);
    stringEntry.terminator.kind = ir::Terminator::Kind::Return;
    stringEntry.terminator.value = 4;
    stringFunction.blocks.push_back(stringEntry);
    stringSource.functions.push_back(stringFunction);

    auto stringGenerated = llvm_backend::IRGenerator{}.generate(stringSource);
    assert(stringGenerated.ok());
    assert(stringGenerated.module->getFunction("__swan_string_concat"));
    assert(stringGenerated.module->getFunction("__swan_string_compare"));

    std::cerr << "llvm-ir-test: staged generation and backend\n";
    llvm_backend::LLVMModuleResult staged;
    const auto generationStage = llvm_backend::Generator::run(source, staged);
    assert(generationStage.ready());
    assert(llvm_backend::Verifier::run(staged).ready());
    std::cerr << "llvm-ir-test: optimize\n";
    assert(llvm_backend::Optimizer::run(staged, 2).ready());
    assert(llvm_backend::Verifier::run(staged).ready());
    llvm_backend::LLVMObjectResult object;
    std::cerr << "llvm-ir-test: target codegen\n";
    assert(llvm_backend::TargetCodeGenerator::run(staged, object).ready());
    assert(object.ok());
    assert(!object.targetTriple.empty());

    // Exercise the aggressive native machine-code path used by -O3.
    llvm_backend::LLVMObjectResult aggressiveObject;
    assert(llvm_backend::TargetCodeGenerator::run(
        staged, aggressiveObject, {}, {}, 3).ready());
    assert(aggressiveObject.ok());
    const auto objectPath = std::filesystem::temp_directory_path() / "swan-llvm-backend-test.o";
    std::cerr << "llvm-ir-test: emit object\n";
    assert(emitter::Emitter::run(object, objectPath.string()).ready());
    assert(std::filesystem::file_size(objectPath) == object.bytes.size());
    std::filesystem::remove(objectPath);

    const auto irPath = std::filesystem::temp_directory_path() / "swan-llvm-backend-test.ll";
    assert(emitter::Emitter::run(staged, irPath.string()).ready());
    assert(std::filesystem::file_size(irPath) > 0);
    std::filesystem::remove(irPath);

    auto invalidOptimizationLevel = llvm_backend::Optimizer::run(staged, 4);
    assert(invalidOptimizationLevel.state == pipeline::StageState::Failed);

    ir::Module invalidStructMember = source;
    auto& invalidMember = invalidStructMember.functions.back().blocks.front().instructions.front();
    invalidMember.text = "missing";
    const auto rejectedStructMember = llvm_backend::IRGenerator{}.generate(invalidStructMember);
    assert(!rejectedStructMember.ok());

    ir::Module invalidStructStore = source;
    auto& invalidStore = invalidStructStore.functions.back().blocks.front().instructions[2];
    invalidStore.operands[1] = 11;
    const auto rejectedStructStore = llvm_backend::IRGenerator{}.generate(invalidStructStore);
    assert(!rejectedStructStore.ok());

    ir::Module asyncSource;
    ir::Function asyncFunction;
    asyncFunction.symbol = 91;
    asyncFunction.name = "async_value";
    asyncFunction.returnType = {ir::TypeKind::Int, "i64"};
    asyncFunction.isAsync = true;
    ir::BasicBlock asyncEntry;
    asyncEntry.id = 1;
    asyncEntry.name = "entry";
    ir::Instruction asyncConstant;
    asyncConstant.opcode = ir::Opcode::Constant;
    asyncConstant.result = 1;
    asyncConstant.type = {ir::TypeKind::Int, "i64"};
    asyncConstant.text = "123";
    asyncEntry.instructions.push_back(asyncConstant);
    ir::Instruction makeTask;
    makeTask.opcode = ir::Opcode::TaskConstruct;
    makeTask.result = 2;
    makeTask.type = {ir::TypeKind::Int, "i64"};
    makeTask.operands = {1};
    asyncEntry.instructions.push_back(makeTask);
    asyncEntry.terminator.kind = ir::Terminator::Kind::Return;
    asyncEntry.terminator.value = 2;
    asyncFunction.blocks.push_back(asyncEntry);
    asyncSource.functions.push_back(asyncFunction);

    ir::Function awaitFunction;
    awaitFunction.name = "await_value";
    awaitFunction.returnType = {ir::TypeKind::Int, "i64"};
    ir::BasicBlock awaitEntry;
    awaitEntry.id = 2;
    awaitEntry.name = "entry";
    ir::Instruction invokeAsync;
    invokeAsync.opcode = ir::Opcode::Call;
    invokeAsync.result = 3;
    invokeAsync.type = {ir::TypeKind::Task, "Task<Int>"};
    invokeAsync.text = "async_value";
    invokeAsync.symbol = 91;
    awaitEntry.instructions.push_back(invokeAsync);
    ir::Instruction awaitTask;
    awaitTask.opcode = ir::Opcode::TaskGet;
    awaitTask.result = 4;
    awaitTask.type = {ir::TypeKind::Int, "i64"};
    awaitTask.operands = {3};
    awaitEntry.instructions.push_back(awaitTask);
    awaitEntry.terminator.kind = ir::Terminator::Kind::Return;
    awaitEntry.terminator.value = 4;
    awaitFunction.blocks.push_back(awaitEntry);
    asyncSource.functions.push_back(awaitFunction);

    auto asyncGenerated = llvm_backend::IRGenerator{}.generate(asyncSource);
    assert(asyncGenerated.ok());
    assert(asyncGenerated.module->getFunction("async_value")->getReturnType()->isPointerTy());
    assert(asyncGenerated.module->getFunction("__swan_task_new"));
    assert(asyncGenerated.module->getFunction("__swan_task_get"));

    ir::Module payloadEnumSource;
    ir::TypeDeclaration maybeType;
    maybeType.name = "Maybe";
    maybeType.kind = "enum";
    maybeType.members.push_back({92, "None", {ir::TypeKind::Aggregate, "Maybe"}, {}, {}});
    maybeType.members.push_back({93, "Some", {ir::TypeKind::Aggregate, "Maybe"}, {"value", "label"},
                                 {{ir::TypeKind::Int, "i64"}, {ir::TypeKind::String, "string"}}});
    payloadEnumSource.types.push_back(maybeType);
    ir::Function makeSome;
    makeSome.symbol = 94;
    makeSome.name = "make_some";
    makeSome.returnType = {ir::TypeKind::Aggregate, "Maybe"};
    ir::BasicBlock someEntry;
    someEntry.id = 1;
    someEntry.name = "entry";
    ir::Instruction payloadNumber;
    payloadNumber.opcode = ir::Opcode::Constant;
    payloadNumber.result = 1;
    payloadNumber.type = {ir::TypeKind::Int, "i64"};
    payloadNumber.text = "17";
    someEntry.instructions.push_back(payloadNumber);
    ir::Instruction payloadLabel;
    payloadLabel.opcode = ir::Opcode::Constant;
    payloadLabel.result = 2;
    payloadLabel.type = {ir::TypeKind::String, "string"};
    payloadLabel.text = "ready";
    someEntry.instructions.push_back(payloadLabel);
    ir::Instruction someValue;
    someValue.opcode = ir::Opcode::EnumConstruct;
    someValue.result = 3;
    someValue.type = {ir::TypeKind::Aggregate, "Maybe"};
    someValue.operands = {1, 2};
    someValue.text = "Some";
    someValue.symbol = 93;
    someEntry.instructions.push_back(someValue);
    ir::Instruction somePattern;
    somePattern.opcode = ir::Opcode::EnumConstruct;
    somePattern.result = 4;
    somePattern.type = {ir::TypeKind::Aggregate, "Maybe"};
    somePattern.text = "Some";
    somePattern.symbol = 93;
    someEntry.instructions.push_back(somePattern);
    ir::Instruction compareSome;
    compareSome.opcode = ir::Opcode::Binary;
    compareSome.result = 5;
    compareSome.type = {ir::TypeKind::Bool, "bool"};
    compareSome.operands = {3, 4};
    compareSome.text = "==";
    someEntry.instructions.push_back(compareSome);
    someEntry.terminator.kind = ir::Terminator::Kind::Return;
    someEntry.terminator.value = 3;
    makeSome.blocks.push_back(someEntry);
    payloadEnumSource.functions.push_back(makeSome);
    auto payloadEnumGenerated = llvm_backend::IRGenerator{}.generate(payloadEnumSource);
    assert(payloadEnumGenerated.ok());
    assert(payloadEnumGenerated.module->getFunction("__swan_enum_new"));
    assert(payloadEnumGenerated.module->getFunction("__swan_enum_equal"));

    ir::Module overloadSource;
    ir::Function integerOverload;
    integerOverload.symbol = 101;
    integerOverload.name = "convert";
    integerOverload.returnType = {ir::TypeKind::Int, "i64"};
    ir::BasicBlock integerOverloadEntry;
    integerOverloadEntry.id = 1;
    integerOverloadEntry.name = "entry";
    ir::Instruction integerOverloadValue;
    integerOverloadValue.opcode = ir::Opcode::Constant;
    integerOverloadValue.result = 1;
    integerOverloadValue.type = {ir::TypeKind::Int, "i64"};
    integerOverloadValue.text = "8";
    integerOverloadEntry.instructions.push_back(integerOverloadValue);
    integerOverloadEntry.terminator.kind = ir::Terminator::Kind::Return;
    integerOverloadEntry.terminator.value = 1;
    integerOverload.blocks.push_back(integerOverloadEntry);
    overloadSource.functions.push_back(integerOverload);

    ir::Function floatOverload;
    floatOverload.symbol = 102;
    floatOverload.name = "convert";
    floatOverload.returnType = {ir::TypeKind::Float, "f64"};
    ir::BasicBlock floatOverloadEntry;
    floatOverloadEntry.id = 2;
    floatOverloadEntry.name = "entry";
    ir::Instruction floatOverloadValue;
    floatOverloadValue.opcode = ir::Opcode::Constant;
    floatOverloadValue.result = 2;
    floatOverloadValue.type = {ir::TypeKind::Float, "f64"};
    floatOverloadValue.text = "8.5";
    floatOverloadEntry.instructions.push_back(floatOverloadValue);
    floatOverloadEntry.terminator.kind = ir::Terminator::Kind::Return;
    floatOverloadEntry.terminator.value = 2;
    floatOverload.blocks.push_back(floatOverloadEntry);
    overloadSource.functions.push_back(floatOverload);

    ir::Function overloadCaller;
    overloadCaller.name = "call_integer_convert";
    overloadCaller.returnType = {ir::TypeKind::Int, "i64"};
    ir::BasicBlock overloadCallerEntry;
    overloadCallerEntry.id = 3;
    overloadCallerEntry.name = "entry";
    ir::Instruction callIntegerOverload;
    callIntegerOverload.opcode = ir::Opcode::Call;
    callIntegerOverload.result = 3;
    callIntegerOverload.type = {ir::TypeKind::Int, "i64"};
    callIntegerOverload.symbol = 101;
    callIntegerOverload.text = "convert";
    overloadCallerEntry.instructions.push_back(callIntegerOverload);
    overloadCallerEntry.terminator.kind = ir::Terminator::Kind::Return;
    overloadCallerEntry.terminator.value = 3;
    overloadCaller.blocks.push_back(overloadCallerEntry);
    overloadSource.functions.push_back(overloadCaller);

    auto overloadGenerated = llvm_backend::IRGenerator{}.generate(overloadSource);
    assert(overloadGenerated.ok());
    assert(overloadGenerated.module->getFunction("convert$overload$101"));
    assert(overloadGenerated.module->getFunction("convert$overload$102"));
    assert(overloadGenerated.module->getFunction("call_integer_convert"));

    ir::Module invalidAsync = source;
    invalidAsync.functions.front().isAsync = true;
    const auto rejectedAsync = llvm_backend::IRGenerator{}.generate(invalidAsync);
    assert(!rejectedAsync.ok());
    assert(!rejectedAsync.diagnostics.empty());

    ir::Module invalidOperator = source;
    invalidOperator.functions.front().blocks.front().instructions.back().text = "+";
    invalidOperator.functions.front().blocks.front().instructions.back().operands = {1, 1};
    invalidOperator.functions.front().blocks.front().instructions.back().type = {ir::TypeKind::Bool, "bool"};
    const auto rejectedType = llvm_backend::IRGenerator{}.generate(invalidOperator);
    assert(!rejectedType.ok());

    ir::Module invalidLogicalOperands = source;
    invalidLogicalOperands.functions.front().blocks.front().instructions.back().text = "&&";
    invalidLogicalOperands.functions.front().blocks.front().instructions.back().type =
        {ir::TypeKind::Bool, "bool"};
    const auto rejectedIntegerLogical = llvm_backend::IRGenerator{}.generate(invalidLogicalOperands);
    assert(!rejectedIntegerLogical.ok());

    ir::Module invalidBooleanArithmetic = source;
    auto& booleanConstant = invalidBooleanArithmetic.functions.front().blocks.front().instructions.front();
    booleanConstant.type = {ir::TypeKind::Bool, "bool"};
    booleanConstant.text = "true";
    auto& booleanSum = invalidBooleanArithmetic.functions.front().blocks.front().instructions.back();
    booleanSum.operands = {2, 2};
    booleanSum.type = {ir::TypeKind::Bool, "bool"};
    const auto rejectedBooleanArithmetic = llvm_backend::IRGenerator{}.generate(invalidBooleanArithmetic);
    assert(!rejectedBooleanArithmetic.ok());

    ir::Module invalidIntegerNot = source;
    auto& integerNot = invalidIntegerNot.functions.front().blocks.front().instructions.back();
    integerNot.opcode = ir::Opcode::Unary;
    integerNot.text = "!";
    integerNot.operands = {1};
    integerNot.type = {ir::TypeKind::Int, "i64"};
    const auto rejectedIntegerNot = llvm_backend::IRGenerator{}.generate(invalidIntegerNot);
    assert(!rejectedIntegerNot.ok());

    ir::Module duplicateFunction = source;
    duplicateFunction.functions.push_back(duplicateFunction.functions.back());
    const auto rejectedDuplicate = llvm_backend::IRGenerator{}.generate(duplicateFunction);
    assert(!rejectedDuplicate.ok());

    // Fixed-width signed/unsigned scalar types must survive LLVM lowering,
    // including the signedness of integer division and right shifts.
    ir::Module fixedWidth;
    ir::Function unsignedDivide;
    unsignedDivide.name = "unsigned_divide";
    unsignedDivide.returnType = {ir::TypeKind::Int, "u32"};
    unsignedDivide.parameters.push_back(
        {1, ir::InvalidSymbol, "value", {ir::TypeKind::Int, "u32"}});
    ir::BasicBlock unsignedBlock;
    unsignedBlock.id = 1;
    unsignedBlock.name = "entry";
    ir::Instruction divisor;
    divisor.opcode = ir::Opcode::Constant;
    divisor.result = 2;
    divisor.type = {ir::TypeKind::Int, "u32"};
    divisor.text = "2";
    unsignedBlock.instructions.push_back(divisor);
    ir::Instruction quotient;
    quotient.opcode = ir::Opcode::Binary;
    quotient.result = 3;
    quotient.type = {ir::TypeKind::Int, "u32"};
    quotient.operands = {1, 2};
    quotient.text = "/";
    unsignedBlock.instructions.push_back(quotient);
    unsignedBlock.terminator.kind = ir::Terminator::Kind::Return;
    unsignedBlock.terminator.value = 3;
    unsignedDivide.blocks.push_back(std::move(unsignedBlock));
    fixedWidth.functions.push_back(std::move(unsignedDivide));

    ir::Function unsignedCompare;
    unsignedCompare.name = "unsigned_compare";
    unsignedCompare.returnType = {ir::TypeKind::Bool, "bool"};
    unsignedCompare.parameters.push_back(
        {4, ir::InvalidSymbol, "left", {ir::TypeKind::Int, "u32"}});
    unsignedCompare.parameters.push_back(
        {5, ir::InvalidSymbol, "right", {ir::TypeKind::Int, "u32"}});
    ir::BasicBlock compareBlock;
    compareBlock.id = 3;
    compareBlock.name = "entry";
    ir::Instruction comparison;
    comparison.opcode = ir::Opcode::Binary;
    comparison.result = 6;
    comparison.type = {ir::TypeKind::Bool, "bool"};
    comparison.operands = {4, 5};
    comparison.text = "<";
    compareBlock.instructions.push_back(comparison);
    compareBlock.terminator.kind = ir::Terminator::Kind::Return;
    compareBlock.terminator.value = 6;
    unsignedCompare.blocks.push_back(std::move(compareBlock));
    fixedWidth.functions.push_back(std::move(unsignedCompare));

    ir::Function unsignedShift;
    unsignedShift.name = "unsigned_shift";
    unsignedShift.returnType = {ir::TypeKind::Int, "u32"};
    unsignedShift.parameters.push_back(
        {10, ir::InvalidSymbol, "value", {ir::TypeKind::Int, "u32"}});
    ir::BasicBlock shiftBlock;
    shiftBlock.id = 5;
    shiftBlock.name = "entry";
    ir::Instruction shiftAmount;
    shiftAmount.opcode = ir::Opcode::Constant;
    shiftAmount.result = 11;
    shiftAmount.type = {ir::TypeKind::Int, "u32"};
    shiftAmount.text = "1";
    shiftBlock.instructions.push_back(shiftAmount);
    ir::Instruction shifted;
    shifted.opcode = ir::Opcode::Binary;
    shifted.result = 12;
    shifted.type = {ir::TypeKind::Int, "u32"};
    shifted.operands = {10, 11};
    shifted.text = ">>";
    shiftBlock.instructions.push_back(shifted);
    shiftBlock.terminator.kind = ir::Terminator::Kind::Return;
    shiftBlock.terminator.value = 12;
    unsignedShift.blocks.push_back(std::move(shiftBlock));
    fixedWidth.functions.push_back(std::move(unsignedShift));

    ir::Function singlePrecision;
    singlePrecision.name = "single_precision_add";
    singlePrecision.returnType = {ir::TypeKind::Float, "f32"};
    singlePrecision.parameters.push_back(
        {7, ir::InvalidSymbol, "left", {ir::TypeKind::Float, "f32"}});
    singlePrecision.parameters.push_back(
        {8, ir::InvalidSymbol, "right", {ir::TypeKind::Float, "f32"}});
    ir::BasicBlock floatBlock;
    floatBlock.id = 4;
    floatBlock.name = "entry";
    ir::Instruction floatSum;
    floatSum.opcode = ir::Opcode::Binary;
    floatSum.result = 9;
    floatSum.type = {ir::TypeKind::Float, "f32"};
    floatSum.operands = {7, 8};
    floatSum.text = "+";
    floatBlock.instructions.push_back(floatSum);
    floatBlock.terminator.kind = ir::Terminator::Kind::Return;
    floatBlock.terminator.value = 9;
    singlePrecision.blocks.push_back(std::move(floatBlock));
    fixedWidth.functions.push_back(std::move(singlePrecision));

    const auto fixedWidthLLVM = llvm_backend::IRGenerator{}.generate(fixedWidth);
    assert(fixedWidthLLVM.ok());
    auto* loweredUnsigned = fixedWidthLLVM.module->getFunction("unsigned_divide");
    assert(loweredUnsigned);
    assert(loweredUnsigned->getReturnType()->isIntegerTy(32));
    assert(loweredUnsigned->getArg(0)->getType()->isIntegerTy(32));
    bool sawUnsignedDivide = false;
    for (const auto& block : *loweredUnsigned) {
        for (const auto& instruction : block) {
            const auto* binary = llvm::dyn_cast<llvm::BinaryOperator>(&instruction);
            sawUnsignedDivide |= binary && binary->getOpcode() == llvm::Instruction::UDiv;
        }
    }
    assert(sawUnsignedDivide);

    ir::Module outOfRangeUnsigned = fixedWidth;
    outOfRangeUnsigned.functions.erase(
        std::remove_if(outOfRangeUnsigned.functions.begin(), outOfRangeUnsigned.functions.end(),
            [](const ir::Function& function) { return function.name != "unsigned_divide"; }),
        outOfRangeUnsigned.functions.end());
    outOfRangeUnsigned.functions.front().returnType = {ir::TypeKind::Int, "u8"};
    outOfRangeUnsigned.functions.front().parameters.front().type =
        {ir::TypeKind::Int, "u8"};
    outOfRangeUnsigned.functions.front().blocks.front().instructions.front().type =
        {ir::TypeKind::Int, "u8"};
    outOfRangeUnsigned.functions.front().blocks.front().instructions.front().text = "256";
    outOfRangeUnsigned.functions.front().blocks.front().instructions.back().type =
        {ir::TypeKind::Int, "u8"};
    assert(!llvm_backend::IRGenerator{}.generate(outOfRangeUnsigned).ok());

    ir::Module outOfRangeSigned = outOfRangeUnsigned;
    outOfRangeSigned.functions.front().returnType = {ir::TypeKind::Int, "i8"};
    outOfRangeSigned.functions.front().parameters.front().type =
        {ir::TypeKind::Int, "i8"};
    outOfRangeSigned.functions.front().blocks.front().instructions.front().type =
        {ir::TypeKind::Int, "i8"};
    outOfRangeSigned.functions.front().blocks.front().instructions.front().text = "128";
    outOfRangeSigned.functions.front().blocks.front().instructions.back().type =
        {ir::TypeKind::Int, "i8"};
    assert(!llvm_backend::IRGenerator{}.generate(outOfRangeSigned).ok());

    ir::Module maximumUnsigned;
    ir::Function maximumFunction;
    maximumFunction.name = "maximum_u64";
    maximumFunction.returnType = {ir::TypeKind::Int, "u64"};
    ir::BasicBlock maximumBlock;
    maximumBlock.id = 6;
    maximumBlock.name = "entry";
    ir::Instruction maximumConstant;
    maximumConstant.opcode = ir::Opcode::Constant;
    maximumConstant.result = 1;
    maximumConstant.type = {ir::TypeKind::Int, "u64"};
    maximumConstant.text = "18446744073709551615";
    maximumBlock.instructions.push_back(maximumConstant);
    maximumBlock.terminator.kind = ir::Terminator::Kind::Return;
    maximumBlock.terminator.value = 1;
    maximumFunction.blocks.push_back(std::move(maximumBlock));
    maximumUnsigned.functions.push_back(std::move(maximumFunction));
    const auto maximumLLVM = llvm_backend::IRGenerator{}.generate(maximumUnsigned);
    assert(maximumLLVM.ok());
    auto* maximumLowered = maximumLLVM.module->getFunction("maximum_u64");
    assert(maximumLowered && maximumLowered->getReturnType()->isIntegerTy(64));

    auto* loweredShift = fixedWidthLLVM.module->getFunction("unsigned_shift");
    assert(loweredShift);
    bool sawLogicalRightShift = false;
    for (const auto& block : *loweredShift) {
        for (const auto& instruction : block) {
            const auto* binary = llvm::dyn_cast<llvm::BinaryOperator>(&instruction);
            sawLogicalRightShift |= binary && binary->getOpcode() == llvm::Instruction::LShr;
        }
    }
    assert(sawLogicalRightShift);
    auto* loweredCompare = fixedWidthLLVM.module->getFunction("unsigned_compare");
    assert(loweredCompare && loweredCompare->getReturnType()->isIntegerTy(1));
    bool sawUnsignedCompare = false;
    for (const auto& block : *loweredCompare) {
        for (const auto& instruction : block) {
            const auto* compare = llvm::dyn_cast<llvm::ICmpInst>(&instruction);
            sawUnsignedCompare |= compare && compare->getPredicate() == llvm::CmpInst::ICMP_ULT;
        }
    }
    assert(sawUnsignedCompare);
    auto* loweredFloat = fixedWidthLLVM.module->getFunction("single_precision_add");
    assert(loweredFloat && loweredFloat->getReturnType()->isFloatTy());
    assert(loweredFloat->getArg(0)->getType()->isFloatTy());
    assert(loweredFloat->getArg(1)->getType()->isFloatTy());
    bool sawFloatAdd = false;
    for (const auto& block : *loweredFloat) {
        for (const auto& instruction : block) {
            const auto* binary = llvm::dyn_cast<llvm::BinaryOperator>(&instruction);
            sawFloatAdd |= binary && binary->getOpcode() == llvm::Instruction::FAdd &&
                           binary->getType()->isFloatTy();
        }
    }
    assert(sawFloatAdd);
    return 0;
}
