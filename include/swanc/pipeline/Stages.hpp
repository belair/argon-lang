#pragma once
#include "swanc/pipeline/Stage.hpp"
#include "swanc/frontend/SourceManager.hpp"
#include "swanc/frontend/ModuleResolver.hpp"
#include "swanc/ir/IR.hpp"
#include "swanc/hir/HIR.hpp"
#include "swanc/thir/THIR.hpp"
#include "swanc/sil/SIL.hpp"
#include "swanc/mir/MIR.hpp"
#include "swanc/cmm/CMM.hpp"
#include "swanc/linker/Linker.hpp"

namespace swanc::monomorphization {
class Collector { public: static pipeline::StageResult run(const ir::Module& module); };
class Specializer { public: static pipeline::StageResult run(ir::Module& module); };
}
namespace swanc::llvm_backend {
struct LLVMModuleResult;
struct LLVMObjectResult;
class Generator {
public:
    static pipeline::StageResult run();
    static pipeline::StageResult run(const ir::Module& source, LLVMModuleResult& output);
};
class Verifier {
public:
    static pipeline::StageResult run();
    static pipeline::StageResult run(const LLVMModuleResult& module);
};
class Optimizer {
public:
    static pipeline::StageResult run();
    static pipeline::StageResult run(LLVMModuleResult& module, unsigned optimizationLevel = 2, const std::string& cpu = {});
};
class TargetCodeGenerator {
public:
    static pipeline::StageResult run();
    static pipeline::StageResult run(
        LLVMModuleResult& module,
        LLVMObjectResult& output,
        const std::string& targetTriple = {},
        const std::string& cpu = "generic",
        unsigned optimizationLevel = 2
    );
};
}
namespace swanc::emitter {
class Emitter {
public:
    static pipeline::StageResult run();
    static pipeline::StageResult run(const llvm_backend::LLVMObjectResult& object,
                                     const std::string& outputPath);
    static pipeline::StageResult run(const llvm_backend::LLVMModuleResult& module,
                                     const std::string& outputPath);
};
}
