#pragma once

#include <iostream>
#include <vector>
#include <unordered_set>
#include <unordered_map>
#include <random>

#include "entities/vector.h"

struct Step {
    size_t i;
    size_t j;
    int sign;
};

struct Candidate {
    Step step;
    Vector vector;
    double score;
};

struct ReduceParameters {
    bool verbose;
    int maxAbsValue;
    double coverWeight;
    double oneStepWeight;
    double hammingWeight;
    double matchesWeight;
    std::string strategy;
    bool removeUnused;
};

class VectorReducer {
    int dimension;
    std::unordered_set<Vector> targets;
    std::vector<Vector> basis;

    std::uniform_real_distribution<double> uniform;
    std::unordered_set<Vector> uncovered;
    std::unordered_set<Vector> pool;
    std::vector<Vector> vectors;
    std::vector<Step> steps;
public:
    VectorReducer();

    void setTargets(const std::vector<std::vector<int>>& newTargets);
    int getTargetsCount() const;

    void printTask() const;
    int reduce(const ReduceParameters& parameters, std::mt19937& generator);
    int reduceBruteForce(size_t maxSteps, bool verbose);
private:
    void initialize();
    void addCandidate(const Candidate& candidate);
    void removeUnused();

    bool verify() const;

    std::vector<Candidate> getCandidates(int maxAbsValue) const;
    void scoreCandidates(std::vector<Candidate>& candidates, const ReduceParameters& parameters) const;
    void addOneStepScores(std::vector<Candidate>& candidates, const ReduceParameters& parameters) const;

    Candidate selectCandidate(const std::vector<Candidate>& candidates, const std::string& strategy, std::mt19937& generator);
    Candidate selectGreedyCandidate(const std::vector<Candidate> &candidates);
    Candidate selectGreedyAlternativeCandidate(const std::vector<Candidate> &candidates, std::mt19937& generator);
    Candidate selectGreedyRandomCandidate(const std::vector<Candidate> &candidates, std::mt19937& generator);

    int bruteForce(size_t maxSteps, size_t nonTarget);
};
