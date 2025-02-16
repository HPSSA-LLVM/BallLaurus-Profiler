// Ball-Larus Path Profiler LLVM Pass
#include "llvm/IR/PassManager.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/Dominators.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ProfileData/InstrProf.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include <algorithm>

using namespace llvm;

namespace
{

    struct Edge
    {
        BasicBlock *src;
        BasicBlock *dst;
        int frequency;
        bool operator<(const Edge &other) const
        {
            return frequency > other.frequency; // For max spanning tree
        }
    };

    struct PathProfiler : public PassInfoMixin<PathProfiler>
    {
        DenseMap<BasicBlock *, int> blockIds;
        DenseMap<std::pair<BasicBlock *, BasicBlock *>, int> edgeIds;
        DenseMap<int, int> pathFrequencies;
        DenseMap<BasicBlock *, int> numPathsToExit;
        SmallVector<Edge, 16> edges;
        SmallPtrSet<std::pair<BasicBlock *, BasicBlock *>, 16> spanningTreeEdges;
        GlobalVariable *pathCountArray = nullptr;
        int pathCounter = 0;

        void assignBlockIds(Function &F)
        {
            int id = 0;
            for (auto &BB : F)
            {
                blockIds[&BB] = id++;
            }
        }

        void assignEdgeIds(Function &F)
        {
            int id = 0;
            for (auto &BB : F)
            {
                for (succ_iterator SI = succ_begin(&BB), SE = succ_end(&BB); SI != SE; ++SI)
                {
                    edgeIds[{&BB, *SI}] = id++;
                    edges.push_back({&BB, *SI, estimateEdgeFrequency(&BB, *SI)});
                }
            }
        }

        int estimateEdgeFrequency(BasicBlock *Src, BasicBlock *Dst)
        {
            int srcWeight = Src->size();
            int dstWeight = Dst->size();
            return srcWeight + dstWeight; // Heuristic based on basic block size
        }

        void buildSpanningTree(Function &F)
        {
            std::sort(edges.begin(), edges.end()); // Max spanning tree
            SmallPtrSet<BasicBlock *, 16> visited;

            for (auto &edge : edges)
            {
                if (visited.count(edge.src) && visited.count(edge.dst))
                    continue;
                spanningTreeEdges.insert({edge.src, edge.dst});
                visited.insert(edge.src);
                visited.insert(edge.dst);
            }
        }

        void allocatePathCounterArray(Module &M, int size)
        {
            LLVMContext &Context = M.getContext();
            ArrayType *ArrayTy = ArrayType::get(Type::getInt32Ty(Context), size);
            pathCountArray = new GlobalVariable(
                M, ArrayTy, false, GlobalValue::InternalLinkage,
                ConstantAggregateZero::get(ArrayTy), "path_counts");
        }

        void instrumentEdges(Function &F)
        {
            LLVMContext &Context = F.getContext();
            IRBuilder<> Builder(Context);

            for (auto &edge : edges)
            {
                if (spanningTreeEdges.count({edge.src, edge.dst}))
                    continue; // Skip tree edges

                Builder.SetInsertPoint(edge.src->getTerminator());
                Value *edgeId = Builder.getInt32(edgeIds[{edge.src, edge.dst}]);

                Value *GEP = Builder.CreateGEP(
                    Type::getInt32Ty(Context), pathCountArray,
                    {Builder.getInt32(0), edgeId});

                Value *OldVal = Builder.CreateLoad(Type::getInt32Ty(Context), GEP);
                Value *NewVal = Builder.CreateAdd(OldVal, Builder.getInt32(1));
                Builder.CreateStore(NewVal, GEP);
            }
        }

        void aggregatePathFrequencies(Function &F)
        {
            LLVMContext &Context = F.getContext();
            IRBuilder<> Builder(&*F.getEntryBlock().getFirstInsertionPt());

            for (const auto &edge : edgeIds)
            {
                Value *GEP = Builder.CreateGEP(
                    Type::getInt32Ty(Context), pathCountArray,
                    {Builder.getInt32(0), Builder.getInt32(edge.second)});

                Value *Count = Builder.CreateLoad(Type::getInt32Ty(Context), GEP);
                pathFrequencies[edge.second] = dyn_cast<ConstantInt>(Count)->getSExtValue();
            }
        }

        void emitProfileData(Function &F)
        {
            Module *M = F.getParent();
            LLVMContext &Context = M->getContext();
            Metadata *PathMeta[2];

            for (const auto &entry : pathFrequencies)
            {
                PathMeta[0] = ConstantAsMetadata::get(ConstantInt::get(Type::getInt32Ty(Context), entry.first));
                PathMeta[1] = ConstantAsMetadata::get(ConstantInt::get(Type::getInt32Ty(Context), entry.second));

                MDNode *Node = MDNode::get(Context, PathMeta);
                NamedMDNode *ProfileData = M->getOrInsertNamedMetadata("llvm.instr_prof");
                ProfileData->addOperand(Node);
            }
        }

        void findMostFrequentPaths()
        {
            int maxFreq = 0;
            SmallVector<int, 8> mostFrequentPaths;

            for (const auto &entry : pathFrequencies)
            {
                if (entry.second > maxFreq)
                {
                    maxFreq = entry.second;
                    mostFrequentPaths.clear();
                    mostFrequentPaths.push_back(entry.first);
                }
                else if (entry.second == maxFreq)
                {
                    mostFrequentPaths.push_back(entry.first);
                }
            }

            errs() << "Most Frequent Paths:\n";
            for (int pathId : mostFrequentPaths)
            {
                errs() << "Path ID: " << pathId << ", Frequency: " << maxFreq << "\n";
            }
        }

        PreservedAnalyses run(Function &F, FunctionAnalysisManager &FAM)
        {
            assignBlockIds(F);
            assignEdgeIds(F);
            buildSpanningTree(F);
            allocatePathCounterArray(*F.getParent(), edgeIds.size());
            instrumentEdges(F);
            aggregatePathFrequencies(F);
            emitProfileData(F);
            findMostFrequentPaths();
            return PreservedAnalyses::all();
        }
    };

} // namespace

// Register the pass
// Register the pass
extern "C" PassPluginLibraryInfo llvmGetPassPluginInfo()
{
    return {LLVM_PLUGIN_API_VERSION, "PathProfiler", LLVM_VERSION_STRING,
            [](PassBuilder &PB)
            {
                PB.registerPipelineParsingCallback(
                    [](StringRef Name, FunctionPassManager &FPM,
                       ArrayRef<PassBuilder::PipelineElement>)
                    {
                        if (Name == "path-profiler")
                        {
                            FPM.addPass(PathProfiler());
                            return true;
                        }
                        return false;
                    });
            }};
}