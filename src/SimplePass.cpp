#include "llvm/IR/Function.h"
#include "llvm/IR/Instruction.h"
#include "llvm/Pass.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

namespace
{
    class PrintInstructionsPass : public PassInfoMixin<PrintInstructionsPass>
    {
    public:
        // The main method for the pass
        PreservedAnalyses run(Function &F, FunctionAnalysisManager &)
        {
            // Iterate over each basic block in the function
            for (auto &BB : F)
            {
                // Iterate over each instruction in the basic block
                for (auto &I : BB)
                {
                    // Print the instruction
                    errs() << I << "\n";
                }
            }

            // Indicate that the pass does not modify the IR
            return PreservedAnalyses::all();
        }
    };
} // namespace

// Register the pass with the LLVM framework
extern "C" PassPluginLibraryInfo llvmGetPassPluginInfo()
{
    return {LLVM_PLUGIN_API_VERSION, "PrintInstructionsPass", LLVM_VERSION_STRING,
            [](PassBuilder &PB)
            {
                PB.registerPipelineParsingCallback(
                    [](StringRef Name, FunctionPassManager &FPM,
                       ArrayRef<PassBuilder::PipelineElement>)
                    {
                        if (Name == "instnamepass")
                        {
                            FPM.addPass(PrintInstructionsPass());
                            return true;
                        }
                        return false;
                    });
            }};
}
