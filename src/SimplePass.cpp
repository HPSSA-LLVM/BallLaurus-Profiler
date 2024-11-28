//=============================================================================
// FILE:
//    HelloPass.cpp
//    https://github.com/banach-space/llvm-tutor/blob/main/HelloWorld/HelloWorld.cpp
//
// DESCRIPTION:
//    Visits all functions in a module, prints their names and the number of
//    arguments via stderr. Strictly speaking, this is an analysis pass (i.e.
//    the functions are not modified). However, in order to keep things simple
//    there's no 'print' method here (every analysis pass should implement it).
//
// USAGE:
//    1. Legacy PM
//      opt -load libHelloWorld.dylib -legacy-hello -disable-output `\`
//        <input-llvm-file>
//    2. New PM
//      opt -load-pass-plugin=libHelloWorld.dylib -passes="hello" `\`
//        -disable-output <input-llvm-file>
//
//
// License: MIT
//=============================================================================
#include "llvm/IR/LegacyPassManager.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/Support/raw_ostream.h"

// #include "llvm/Transforms/IPO/PassManagerBuilder.h" // RegisterStandardPasses
#include "llvm/Support/CommandLine.h" // comand line arguments
#include "llvm/Analysis/CFG.h"
#include "llvm/Analysis/DomTreeUpdater.h"
#include "llvm/Analysis/PostDominators.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/InstrTypes.h"
#include "llvm/IR/Instruction.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/NoFolder.h"
#include "llvm/IR/PassManager.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"

using namespace llvm;

static cl::opt<bool> ClTestArgument(
    "hello-test",
    cl::desc("If set will print extra message"),
    cl::init(false));

//-----------------------------------------------------------------------------
// HelloPass implementation
//-----------------------------------------------------------------------------
// No need to expose the internals of the pass to the outside world - keep
// everything in an anonymous namespace.
namespace
{

    // This method implements what the pass does
    void visitor(Function &F)
    {
        errs() << "Hello from: " << F.getName() << "\n";
        errs() << "  number of arguments: " << F.arg_size() << "\n";
        if (ClTestArgument)
            errs() << "ClTestArgument is enabled!\n";
    }

    // New PM implementation
    struct HelloPass : PassInfoMixin<HelloPass>
    {
        // Main entry point, takes IR unit to run the pass on (&F) and the
        // corresponding pass manager (to be queried if need be)
        PreservedAnalyses run(Function &F, FunctionAnalysisManager &)
        {
            errs() << "I'm a function!\n";
            visitor(F);
            int found = 0;
            LLVMContext &Ctx = F.getContext();
            Instruction *binop = nullptr;
            BasicBlock *referenceBB = nullptr;

            ReversePostOrderTraversal<Function *> RPOT(&F);

            for (auto *BB : RPOT)
            {
                for (auto &I : *BB)
                {
                    // Find the first "Add" Instruction.
                    if (strcmp(I.getOpcodeName(), "add") == 0)
                    {
                        binop = &I;
                        referenceBB = BB;
                        found = 1;
                        break;
                    }
                }
                if (found == 1)
                    break;
            }

            // Create a new instruction and replace a new one.
            if (binop != NULL)
            {
                errs() << "We are modifying this Instruction: " << binop->getName().str()
                       << "\n";
                IRBuilder<NoFolder> Builder(binop);

                // Create Constants
                Value *op1 = ConstantInt::get(Type::getInt32Ty(Ctx), 456);
                Value *op2 = ConstantInt::get(Type::getInt32Ty(Ctx), 534);
                Value *newInst = Builder.CreateMul(op1, op2, "mul_1");

                // binop->replaceAllUsesWith(newInst);
                // binop->eraseFromParent();
            }
            return PreservedAnalyses::all();
        }
    };
} // namespace

//-----------------------------------------------------------------------------
// New PM Registration
//-----------------------------------------------------------------------------
llvm::PassPluginLibraryInfo getHelloPassPluginInfo()
{
    return {LLVM_PLUGIN_API_VERSION, "Hello", LLVM_VERSION_STRING,
            [](PassBuilder &PB)
            {
                PB.registerVectorizerStartEPCallback(
                    [](FunctionPassManager &PM, OptimizationLevel Level)
                    {
                        PM.addPass(HelloPass());
                    });
                PB.registerPipelineParsingCallback(
                    [](StringRef Name, llvm::FunctionPassManager &PM,
                       ArrayRef<llvm::PassBuilder::PipelineElement>)
                    {
                        if (Name == "hello-new-pm")
                        {
                            PM.addPass(HelloPass());
                            return true;
                        }
                        return false;
                    });
            }};
}

// This is the core interface for pass plugins. It guarantees that 'opt' will
// be able to recognize HelloPass when added to the pass pipeline on the
// command line, i.e. via '-passes=hello'
extern "C" LLVM_ATTRIBUTE_WEAK ::llvm::PassPluginLibraryInfo
llvmGetPassPluginInfo()
{
    return getHelloPassPluginInfo();
}