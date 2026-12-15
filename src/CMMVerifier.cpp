#include "swanc/cmm/CMM.hpp"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>

namespace swanc::cmm {
namespace {

std::vector<mir::BlockId> verifierSuccessors(const mir::BasicBlock& block) {
    std::vector<mir::BlockId> result;
    const auto append = [&](mir::BlockId target) {
        if (target && std::find(result.begin(), result.end(), target) == result.end())
            result.push_back(target);
    };
    switch (block.terminator.kind) {
    case mir::TerminatorKind::Goto:
        append(block.terminator.target);
        break;
    case mir::TerminatorKind::Switch:
        append(block.terminator.target);
        append(block.terminator.otherwise);
        for (const auto& target : block.terminator.targets) append(target.target);
        break;
    case mir::TerminatorKind::Call:
        append(block.terminator.target);
        break;
    default:
        break;
    }
    return result;
}

} // namespace

std::vector<Diagnostic> Verifier::verify(const mir::Module& module, const Plan& plan) {
    std::vector<Diagnostic> diagnostics;
    auto report = [&](const std::string& message, const std::string& function,
                      mir::BlockId block = mir::InvalidBlock,
                      mir::LocalId local = mir::InvalidLocal) {
        diagnostics.push_back({message, function, block, local});
    };

    for (const auto& error : mir::Verifier::verify(module))
        report("invalid MIR input: " + error.message, error.function, error.block, error.local);

    if (plan.analysis.functions.size() != module.functions.size()) {
        report("CMM analysis does not cover every MIR function", {});
        return diagnostics;
    }

    for (std::size_t f = 0; f < module.functions.size(); ++f) {
        const auto& function = module.functions[f];
        const auto& facts = plan.analysis.functions[f];
        if (facts.name != function.name || facts.locals.size() != function.locals.size()) {
            report("CMM local facts do not match the MIR function", function.name);
            continue;
        }

        // Raw pointer parameters have borrowed semantics in the current MIR
        // ABI. Reject direct returns independently of dataflow annotations,
        // but only on reachable paths: dead blocks cannot create an escape.
        const auto controlFlow = mir::DataflowAnalysis::run(function);
        const std::unordered_set<mir::BlockId> reachable(
            controlFlow.reachableBlocks.begin(), controlFlow.reachableBlocks.end());
        for (const auto& local : function.locals) {
            if (!local.argument || local.type.kind != ir::TypeKind::Pointer) continue;
            for (const auto& block : function.blocks) {
                if (!reachable.count(block.id)) continue;
                if (block.terminator.kind == mir::TerminatorKind::Return &&
                    block.terminator.returnValue == local.id) {
                    report("borrowed value escapes its proven lifetime",
                           function.name, block.id, local.id);
                    break;
                }
            }
        }

        for (const auto& local : function.locals) {
            if (!local.id || static_cast<std::size_t>(local.id) > facts.locals.size()) {
                report("CMM plan references an invalid local declaration", function.name,
                       mir::InvalidBlock, local.id);
                continue;
            }
            const auto& item = facts.locals[static_cast<std::size_t>(local.id - 1)];
            if (item.local != local.id) {
                report("CMM local fact ID does not match its MIR declaration", function.name,
                       mir::InvalidBlock, local.id);
                continue;
            }
            if (!item.alignment || (item.alignment & (item.alignment - 1)) != 0)
                report("CMM local alignment must be a nonzero power of two", function.name,
                       mir::InvalidBlock, local.id);
            if (!item.size)
                report("CMM local has a zero-sized storage layout", function.name,
                       mir::InvalidBlock, local.id);
            if (item.borrowedEscape && item.escape != EscapeKind::None)
                report("borrowed value escapes its proven lifetime", function.name,
                       mir::InvalidBlock, local.id);
            if (item.borrowedOwner != mir::InvalidLocal) {
                const auto* owner = function.local(item.borrowedOwner);
                if (item.ownership != OwnershipKind::Borrowed || !owner ||
                    !owner->storageAddress) {
                    report("borrowed alias has no valid symbol-backed owner",
                           function.name, mir::InvalidBlock, local.id);
                    continue;
                }

                const mir::BasicBlock* definitionBlock = nullptr;
                std::size_t definitionIndex = static_cast<std::size_t>(-1);
                std::size_t definitionCount = 0;
                for (const auto& candidate : function.blocks) {
                    if (!reachable.count(candidate.id)) continue;
                    for (std::size_t index = 0; index < candidate.statements.size(); ++index) {
                        const auto& statement = candidate.statements[index];
                        if (statement.kind != mir::StatementKind::Assign ||
                            statement.destination != local.id ||
                            statement.sourceOpcode != ir::Opcode::Load ||
                            statement.operands.empty() ||
                            statement.operands.front() != item.borrowedOwner)
                            continue;
                        definitionBlock = &candidate;
                        definitionIndex = index;
                        ++definitionCount;
                    }
                }
                bool validBorrow = definitionCount == 1;
                if (!validBorrow)
                    report("borrowed alias must have one Load from its recorded owner",
                           function.name, mir::InvalidBlock, local.id);

                const ir::TypeKind borrowedKind =
                    local.type.kind == ir::TypeKind::Unknown
                        ? owner->type.kind : local.type.kind;
                std::unordered_set<mir::BlockId> useBlocks;
                std::unordered_map<mir::BlockId, std::size_t> lastUseByBlock;
                for (const auto& candidate : function.blocks) {
                    if (!reachable.count(candidate.id)) continue;
                    for (std::size_t index = 0; index < candidate.statements.size(); ++index) {
                        const auto& statement = candidate.statements[index];
                        for (std::size_t operand = 0;
                             operand < statement.operands.size(); ++operand) {
                            if (statement.operands[operand] != local.id) continue;
                            if (candidate.id == (definitionBlock
                                    ? definitionBlock->id : mir::InvalidBlock) &&
                                index <= definitionIndex) {
                                validBorrow = false;
                                continue;
                            }
                            const bool receiver = operand == 0 &&
                                ((borrowedKind == ir::TypeKind::Array &&
                                  (statement.sourceOpcode == ir::Opcode::GetIndex ||
                                   statement.sourceOpcode == ir::Opcode::SetIndex)) ||
                                 (borrowedKind == ir::TypeKind::Aggregate &&
                                  (statement.sourceOpcode == ir::Opcode::GetMember ||
                                   statement.sourceOpcode == ir::Opcode::SetMember)) ||
                                 (borrowedKind == ir::TypeKind::String &&
                                  statement.sourceOpcode == ir::Opcode::GetIndex));
                            if (!receiver) {
                                validBorrow = false;
                                continue;
                            }
                            useBlocks.insert(candidate.id);
                            lastUseByBlock[candidate.id] = index;
                        }
                    }
                    if (candidate.terminator.returnValue == local.id ||
                        candidate.terminator.condition == local.id ||
                        std::find(candidate.terminator.callArguments.begin(),
                                  candidate.terminator.callArguments.end(), local.id) !=
                            candidate.terminator.callArguments.end())
                        validBorrow = false;
                }
                if (useBlocks.empty()) validBorrow = false;

                std::unordered_map<mir::BlockId, std::size_t> predecessorCount;
                for (const auto& candidate : function.blocks) {
                    if (!reachable.count(candidate.id)) continue;
                    for (const auto successor : verifierSuccessors(candidate))
                        if (reachable.count(successor))
                            ++predecessorCount[successor];
                }

                std::vector<const mir::BasicBlock*> chain;
                std::unordered_set<mir::BlockId> visited;
                mir::BlockId current = definitionBlock
                    ? definitionBlock->id : mir::InvalidBlock;
                while (validBorrow && !useBlocks.empty()) {
                    if (!current || !visited.insert(current).second) {
                        validBorrow = false;
                        break;
                    }
                    const auto* currentBlock = function.block(current);
                    if (!currentBlock) {
                        validBorrow = false;
                        break;
                    }
                    chain.push_back(currentBlock);
                    useBlocks.erase(current);
                    if (useBlocks.empty()) break;
                    const auto nextBlocks = verifierSuccessors(*currentBlock);
                    if (nextBlocks.size() != 1 ||
                        !reachable.count(nextBlocks.front()) ||
                        predecessorCount[nextBlocks.front()] != 1) {
                        validBorrow = false;
                        break;
                    }
                    current = nextBlocks.front();
                }

                if (validBorrow && !chain.empty()) {
                    const auto* finalUseBlock = chain.back();
                    const auto finalUse = lastUseByBlock.find(finalUseBlock->id);
                    validBorrow = finalUse != lastUseByBlock.end() &&
                        finalUseBlock->id == item.borrowedLastUseBlock &&
                        finalUse->second == item.borrowedLastUseStatement;
                    for (std::size_t chainIndex = 0;
                         validBorrow && chainIndex < chain.size(); ++chainIndex) {
                        const auto& chainBlock = *chain[chainIndex];
                        const std::size_t firstStatement = chainIndex == 0
                            ? definitionIndex + 1 : 0;
                        const std::size_t endStatement =
                            chainIndex + 1 == chain.size()
                                ? item.borrowedLastUseStatement + 1
                                : chainBlock.statements.size();
                        for (std::size_t index = firstStatement;
                             index < endStatement; ++index) {
                            const auto opcode = chainBlock.statements[index].sourceOpcode;
                            if (opcode == ir::Opcode::Store ||
                                opcode == ir::Opcode::Call ||
                                opcode == ir::Opcode::IndirectCall ||
                                opcode == ir::Opcode::TaskGet) {
                                validBorrow = false;
                                break;
                            }
                        }
                        if (chainIndex + 1 < chain.size() &&
                            chainBlock.terminator.kind == mir::TerminatorKind::Call)
                            validBorrow = false;
                    }
                } else {
                    validBorrow = false;
                }

                if (!validBorrow)
                    report("borrowed alias does not satisfy its straight-line receiver lifetime proof",
                           function.name, item.borrowedLastUseBlock, local.id);
            } else if (item.borrowedLastUseBlock != mir::InvalidBlock ||
                       item.borrowedLastUseStatement !=
                           static_cast<std::size_t>(-1)) {
                report("borrowed alias has incomplete owner lifetime metadata",
                       function.name, mir::InvalidBlock, local.id);
            }

            if (item.storage == StorageKind::Stack) {
                if (item.offset == static_cast<std::size_t>(-1) ||
                    item.offset > facts.stackSize ||
                    item.size > facts.stackSize - item.offset)
                    report("stack local lies outside its planned frame", function.name,
                           mir::InvalidBlock, local.id);
            } else if (item.storage == StorageKind::AsyncFrame) {
                if (item.offset == static_cast<std::size_t>(-1) ||
                    item.offset > facts.asyncFrameSize ||
                    item.size > facts.asyncFrameSize - item.offset)
                    report("async local lies outside its planned frame", function.name,
                           mir::InvalidBlock, local.id);
            } else if (item.offset != static_cast<std::size_t>(-1)) {
                report("register or heap local unexpectedly has a frame offset", function.name,
                       mir::InvalidBlock, local.id);
            }
            if ((item.storage == StorageKind::Stack ||
                 item.storage == StorageKind::AsyncFrame) &&
                item.offset != static_cast<std::size_t>(-1) && item.alignment &&
                item.offset % item.alignment != 0)
                report("frame local offset does not satisfy its required alignment",
                       function.name, mir::InvalidBlock, local.id);
            if (item.storage == StorageKind::AsyncFrame && !function.isAsync)
                report("non-async function local is assigned to an async frame", function.name,
                       mir::InvalidBlock, local.id);
            if (item.storage == StorageKind::Stack && item.escape != EscapeKind::None &&
                local.storageAddress)
                report("escaping address remains in stack storage", function.name,
                       mir::InvalidBlock, local.id);
        }

        // Independently validate frame-slot coloring. Byte ranges may overlap
        // only when both locals have known, disjoint live-block sets.
        for (std::size_t leftIndex = 0; leftIndex < function.locals.size(); ++leftIndex) {
            const auto& leftLocal = function.locals[leftIndex];
            if (!leftLocal.id || static_cast<std::size_t>(leftLocal.id) > facts.locals.size())
                continue;
            const auto& left = facts.locals[static_cast<std::size_t>(leftLocal.id - 1)];
            if (left.offset == static_cast<std::size_t>(-1) ||
                (left.storage != StorageKind::Stack &&
                 left.storage != StorageKind::AsyncFrame)) continue;
            for (std::size_t rightIndex = leftIndex + 1;
                 rightIndex < function.locals.size(); ++rightIndex) {
                const auto& rightLocal = function.locals[rightIndex];
                if (!rightLocal.id ||
                    static_cast<std::size_t>(rightLocal.id) > facts.locals.size()) continue;
                const auto& right = facts.locals[static_cast<std::size_t>(rightLocal.id - 1)];
                if (left.storage != right.storage ||
                    right.offset == static_cast<std::size_t>(-1)) continue;
                const bool overlapsBytes = left.offset <= right.offset
                    ? right.offset - left.offset < left.size
                    : left.offset - right.offset < right.size;
                if (!overlapsBytes) continue;
                bool overlapsLifetime = left.liveBlocks.empty() || right.liveBlocks.empty();
                if (!overlapsLifetime) {
                    for (const auto block : left.liveBlocks) {
                        if (std::find(right.liveBlocks.begin(), right.liveBlocks.end(), block) !=
                            right.liveBlocks.end()) {
                            overlapsLifetime = true;
                            break;
                        }
                    }
                }
                if (overlapsLifetime)
                    report("overlapping frame slots have overlapping or unknown local lifetimes",
                           function.name, mir::InvalidBlock, rightLocal.id);
            }
        }
    }

    std::unordered_set<std::string> operationKeys;
    for (const auto& operation : plan.operations) {
        auto function = std::find_if(module.functions.begin(), module.functions.end(),
            [&](const mir::Function& item) { return item.name == operation.function; });
        if (function == module.functions.end()) {
            report("internal operation references an unknown function", operation.function,
                   operation.block, operation.local);
            continue;
        }
        const auto* block = function->block(operation.block);
        if (!block || operation.statementIndex > block->statements.size()) {
            report("internal operation references an invalid MIR position", operation.function,
                   operation.block, operation.local);
            continue;
        }
        if (operation.edgeTarget != mir::InvalidBlock) {
            const bool validEdgeTarget =
                (block->terminator.kind == mir::TerminatorKind::Goto ||
                 block->terminator.kind == mir::TerminatorKind::Call)
                    ? block->terminator.target == operation.edgeTarget
                    : block->terminator.kind == mir::TerminatorKind::Switch &&
                      (block->terminator.target == operation.edgeTarget ||
                       block->terminator.otherwise == operation.edgeTarget ||
                       std::any_of(block->terminator.targets.begin(),
                           block->terminator.targets.end(), [&](const mir::SwitchTarget& target) {
                               return target.target == operation.edgeTarget;
                           }));
            if (operation.kind != InternalOperationKind::Release || !validEdgeTarget)
                report("internal operation references an invalid cleanup edge",
                       operation.function, operation.block, operation.local);
        }
        const auto* operationLocal = function->local(operation.local);
        if (!operationLocal) {
            report("internal operation references an unknown local", operation.function,
                   operation.block, operation.local);
            continue;
        }
        if (operation.kind == InternalOperationKind::Transfer) {
            bool validTransfer = false;
            if (operation.statementIndex < block->statements.size()) {
                const auto& statement = block->statements[operation.statementIndex];
                const auto* destination = statement.operands.empty()
                    ? nullptr : function->local(statement.operands.front());
                const bool freshValue =
                    (operationLocal->originOpcode == ir::Opcode::Binary &&
                     operationLocal->type.kind == ir::TypeKind::String) ||
                    operationLocal->originOpcode == ir::Opcode::ArrayConstruct ||
                    operationLocal->originOpcode == ir::Opcode::EnumConstruct ||
                    operationLocal->originOpcode == ir::Opcode::TaskConstruct;
                const auto flow = mir::DataflowAnalysis::run(*function);
                const std::unordered_set<mir::BlockId> reachable(
                    flow.reachableBlocks.begin(), flow.reachableBlocks.end());
                std::size_t reachableUses = 0;
                for (const auto& candidate : function->blocks) {
                    if (!reachable.count(candidate.id)) continue;
                    for (const auto& use : candidate.statements)
                        reachableUses += static_cast<std::size_t>(std::count(
                            use.operands.begin(), use.operands.end(), operation.local));
                    reachableUses += candidate.terminator.condition == operation.local;
                    reachableUses += candidate.terminator.returnValue == operation.local;
                    reachableUses += static_cast<std::size_t>(std::count(
                        candidate.terminator.callArguments.begin(),
                        candidate.terminator.callArguments.end(), operation.local));
                }
                validTransfer = flow.ok() &&
                    statement.sourceOpcode == ir::Opcode::Store &&
                    statement.sourceIndex == operation.sourceInstructionIndex &&
                    statement.operands.size() == 2 &&
                    statement.operands.back() == operation.local &&
                    destination && destination->storageAddress &&
                    !operationLocal->argument && !operationLocal->storageAddress &&
                    freshValue && reachableUses == 1;
            }
            if (!validTransfer)
                report("ownership transfer is not a unique-use fresh value stored into local storage",
                       operation.function, operation.block, operation.local);
        }
        const auto facts = std::find_if(plan.analysis.functions.begin(),
                                        plan.analysis.functions.end(),
            [&](const FunctionFacts& item) { return item.name == operation.function; });
        if (facts != plan.analysis.functions.end()) {
            const auto& localFacts = facts->locals[static_cast<std::size_t>(operation.local - 1)];
            const bool ownershipOperation =
                operation.kind == InternalOperationKind::Initialize ||
                operation.kind == InternalOperationKind::Destroy ||
                operation.kind == InternalOperationKind::Retain ||
                operation.kind == InternalOperationKind::Release ||
                operation.kind == InternalOperationKind::ReleaseReplacedValue ||
                operation.kind == InternalOperationKind::Transfer;
            if (ownershipOperation && localFacts.ownership != OwnershipKind::Owned)
                report("ownership operation targets a non-owned local", operation.function,
                       operation.block, operation.local);
            const bool storageOperation =
                operation.kind == InternalOperationKind::StorageLive ||
                operation.kind == InternalOperationKind::StorageDead;
            if (storageOperation && localFacts.storage != StorageKind::Stack &&
                localFacts.storage != StorageKind::AsyncFrame)
                report("storage boundary targets a local without frame storage",
                       operation.function, operation.block, operation.local);
        }
        std::string key;
        const auto appendKeyField = [&](const std::string& field) {
            key += std::to_string(field.size());
            key.push_back(':');
            key += field;
        };
        appendKeyField(operation.function);
        appendKeyField(std::to_string(operation.block));
        appendKeyField(std::to_string(operation.statementIndex));
        appendKeyField(std::to_string(operation.local));
        appendKeyField(std::to_string(static_cast<int>(operation.kind)));
        appendKeyField(std::to_string(operation.edgeTarget));
        if (!operationKeys.insert(key).second)
            report("duplicate compiler-managed internal operation", operation.function,
                   operation.block, operation.local);
    }

    if (!plan.analysis.diagnostics.empty()) {
        for (const auto& error : plan.analysis.diagnostics)
            report(error.message, error.function, error.block, error.local);
    }
    if (!plan.diagnostics.empty()) {
        for (const auto& error : plan.diagnostics)
            report(error.message, error.function, error.block, error.local);
    }
    return diagnostics;
}

Plan Pipeline::run(const mir::Module& module) {
    Plan plan;
    const auto mirErrors = mir::Verifier::verify(module);
    if (!mirErrors.empty()) {
        for (const auto& error : mirErrors)
            plan.diagnostics.push_back({"invalid MIR input: " + error.message,
                                        error.function, error.block, error.local});
        return plan;
    }

    StoragePlanner::run(module, plan);
    RegisterPlanner::run(module, plan);
    StaticStoragePlanner::run(module, plan);
    AsyncStoragePlanner::run(module, plan);
    ABIStoragePlanner::run(module, plan);
    InitializationPlanner::run(module, plan);
    DestructionPlanner::run(module, plan);
    LifetimeBoundaryPlanner::run(module, plan);
    StorageReleasePlanner::run(module, plan);
    // Validate the complete operation stream only after every planner has
    // emitted its initialization, destruction, and lifetime-boundary work.
    InternalOperationGenerator::run(module, plan);

    const auto errors = Verifier::verify(module, plan);
    plan.diagnostics = errors;
    return plan;
}

} // namespace swanc::cmm
