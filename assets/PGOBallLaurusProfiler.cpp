#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/PassManager.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"
#include "llvm/Support/raw_ostream.h"
#include <deque>
#include <set>

using namespace llvm;

namespace
{
    struct Edge
    {
        BasicBlock *src;
        BasicBlock *dst;
        bool operator<(const Edge &other) const
        {
            return std::tie(src, dst) < std::tie(other.src, other.dst);
        }
        Edge(BasicBlock *s, BasicBlock *d) : src(s), dst(d) {}
    };

    struct BallLarusPathProfiling : public PassInfoMixin<BallLarusPathProfiling>
    {
        DenseMap<BasicBlock *, int> numPaths;
        DenseMap<Edge, int> edgeIncs;
        std::set<Edge> spanningTree;
        std::vector<Edge> backEdges;

        void removeBackEdges(Function &F)
        {
            DenseMap<BasicBlock *, bool> visited;
            std::deque<BasicBlock *> worklist;

            for (Function::iterator BB = F.begin(), E = F.end(); BB != E; ++BB)
            {
                visited[&*BB] = false;
            }

            BasicBlock *entry = &F.getEntryBlock();
            worklist.push_back(entry);
            visited[entry] = true;

            while (!worklist.empty())
            {
                BasicBlock *BB = worklist.front();
                worklist.pop_front();

                for (auto Succ : successors(BB))
                {
                    if (visited[Succ])
                    {
                        backEdges.push_back(Edge(BB, Succ));
                    }
                    else
                    {
                        worklist.push_back(Succ);
                        visited[Succ] = true;
                    }
                }
            }

            for (auto &backEdge : backEdges)
            {
                backEdge.src->getTerminator()->replaceUsesOfWith(backEdge.dst, UndefValue::get(backEdge.dst->getType()));
            }
        }

        void reinsertBackEdges()
        {
            for (auto &backEdge : backEdges)
            {
                backEdge.src->getTerminator()->replaceUsesOfWith(UndefValue::get(backEdge.dst->getType()), backEdge.dst);
            }
        }

        void computeNumPaths(Function &F)
        {
            for (Function::iterator BB = F.begin(), E = F.end(); BB != E; ++BB)
            {
                numPaths[&*BB] = 0;
            }
            numPaths[&F.getEntryBlock()] = 1;

            std::deque<BasicBlock *> worklist;
            worklist.push_back(&F.getEntryBlock());

            while (!worklist.empty())
            {
                BasicBlock *BB = worklist.front();
                worklist.pop_front();

                int paths = numPaths[BB];
                for (auto Succ : successors(BB))
                {
                    if (numPaths[Succ] == 0)
                    {
                        worklist.push_back(Succ);
                    }
                    numPaths[Succ] += paths;
                }
            }
        }

        void computeEdgeIncrements(Function &F)
        {
            for (Function::iterator BB = F.begin(), E = F.end(); BB != E; ++BB)
            {
                int inc = 0;
                for (auto Succ : successors(BB))
                {
                    Edge edge(BB, Succ);
                    edgeIncs[edge] = inc;
                    inc += numPaths[Succ];
                }
            }
        }

        void constructMaximalSpanningTree(Function &F)
        {
            std::set<BasicBlock *> visited;
            std::deque<BasicBlock *> worklist;

            worklist.push_back(&F.getEntryBlock());
            visited.insert(&F.getEntryBlock());

            while (!worklist.empty())
            {
                BasicBlock *BB = worklist.front();
                worklist.pop_front();

                for (auto Succ : successors(BB))
                {
                    if (visited.find(Succ) == visited.end())
                    {
                        visited.insert(Succ);
                        worklist.push_back(Succ);
                        spanningTree.insert(Edge(BB, Succ));
                    }
                }
            }
        }

        void instrumentFunction(Function &F)
        {
            LLVMContext &Context = F.getContext();
            IRBuilder<> Builder(Context);

            Module *M = F.getParent();
            ArrayType *CounterArrayType = ArrayType::get(Type::getInt32Ty(Context), edgeIncs.size());
            GlobalVariable *Counters = new GlobalVariable(*M, CounterArrayType, false, GlobalValue::ExternalLinkage, Constant::getNullValue(CounterArrayType), "PathCounters");

            ConstantInt *CounterSize = ConstantInt::get(Type::getInt32Ty(Context), edgeIncs.size());
            new GlobalVariable(*M, Type::getInt32Ty(Context), true, GlobalValue::ExternalLinkage, CounterSize, "PathCounterSize");

            for (auto &Edge : edgeIncs)
            {
                if (spanningTree.find(Edge.first) != spanningTree.end())
                {
                    continue;
                }

                BasicBlock *BB = Edge.first.src;
                BasicBlock *Succ = Edge.first.dst;
                Builder.SetInsertPoint(Succ->getFirstNonPHI());

                Value *CounterIdx = Builder.getInt32(Edge.second);
                Value *CounterPtr = Builder.CreateGEP(Counters, {Builder.getInt32(0), CounterIdx});
                Value *CounterVal = Builder.CreateLoad(CounterPtr);
                Value *Incremented = Builder.CreateAdd(CounterVal, Builder.getInt32(1));
                Builder.CreateStore(Incremented, CounterPtr);
            }

            for (Function::iterator BB = F.begin(), E = F.end(); BB != E; ++BB)
            {
                if (isa<ReturnInst>(BB->getTerminator()))
                {
                    Builder.SetInsertPoint(BB->getTerminator());
                    Function *ReportFunc = cast<Function>(
                        M->getOrInsertFunction(
                             "report_path_counts", FunctionType::get(Type::getVoidTy(Context), false))
                            .getCallee());
                    Builder.CreateCall(ReportFunc);
                }
            }
        }

        PreservedAnalyses run(Function &F, FunctionAnalysisManager &)
        {
            removeBackEdges(F);
            computeNumPaths(F);
            computeEdgeIncrements(F);
            constructMaximalSpanningTree(F);
            instrumentFunction(F);
            reinsertBackEdges();
            return PreservedAnalyses::all();
        }
    };
}

llvm::PassPluginLibraryInfo getBallLarusPathProfilingPluginInfo()
{
    return {LLVM_PLUGIN_API_VERSION, "BallLarusPathProfiling", LLVM_VERSION_STRING, [](PassBuilder &PB)
            {
                PB.registerPipelineParsingCallback([](
                                                       StringRef Name, FunctionPassManager &FPM, ArrayRef<PassBuilder::PipelineElement>)
                                                   {
                    if (Name == "ball-larus-path-profiler") {
                        FPM.addPass(BallLarusPathProfiling());
                        return true;
                    }
                    return false; });
            }};
}

extern "C" LLVM_ATTRIBUTE_WEAK ::llvm::PassPluginLibraryInfo llvmGetPassPluginInfo()
{
    return getBallLarusPathProfilingPluginInfo();
}

// // Report path counts function
// extern "C"
// {
//     int PathCounters[1024];           // Example size, should be properly set in real usage
//     const int PathCounterSize = 1024; // Example size, should match PathCounters

//     void report_path_counts()
//     {
//         std::cout << "Path Counts:" << std::endl;
//         for (int i = 0; i < PathCounterSize; ++i)
//         {
//             std::cout << "Path " << i << ": " << PathCounters[i] << std::endl;
//         }
//     }
// }
