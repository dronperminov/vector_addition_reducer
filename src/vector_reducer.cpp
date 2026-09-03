#include "vector_reducer.h"

VectorReducer::VectorReducer() : uniform(0.0, 1.0) {
    dimension = 0;
}

void VectorReducer::setTargets(const std::vector<std::vector<int>>& newTargets) {
    dimension = (int) newTargets[0].size();

    targets.clear();
    basis.clear();

    for (const auto& target : newTargets)
        targets.insert(Vector(target));

    for (int i = 0; i < dimension; i++) {
        basis.emplace_back(Vector(dimension, i));
        targets.erase(basis[i]);
    }
}

int VectorReducer::getTargetsCount() const {
    return targets.size();
}

void VectorReducer::printTask() const {
    std::cout << "- dimension: " << dimension << std::endl;
    std::cout << "- targets (" << targets.size() << "):" << std::endl;

    for (const Vector& target : targets)
        std::cout << "  " << target << std::endl;
}

int VectorReducer::reduce(const ReduceParameters& parameters, std::mt19937& generator) {
    initialize();

    if (parameters.verbose)
        std::cout << "Start reducing. Uncovered: " << uncovered.size() << " / " << targets.size() << std::endl;

    while (!uncovered.empty()) {
        std::vector<Candidate> candidates = getCandidates(parameters.maxAbsValue);
        scoreCandidates(candidates, parameters);
        Candidate candidate = selectCandidate(candidates, parameters.strategy, generator);
        addCandidate(candidate);

        if (parameters.verbose) {
            std::cout << steps.size() << ": " << candidates.size() << " candidates, best score: " << candidate.score;
            std::cout << " (v" << (dimension + steps.size() - 1) << " = v" << candidate.step.i << (candidate.step.sign > 0 ? " + " : " - ") << "v" << candidate.step.j << "): " << candidate.vector;
            std::cout << ", lost: " << uncovered.size() << std::endl;
        }
    }

    if (parameters.removeUnused) {
        if (parameters.verbose)
            std::cout << "Additions before reducing: " << steps.size() << std::endl;

        removeUnused();

        if (parameters.verbose) {
            std::cout << "Additions after reducing: " << steps.size() << std::endl;
            std::cout << "Verification: " << (verify() ? "ok" : "fail") << std::endl;
        }
    }

    return steps.size();
}

int VectorReducer::reduceBruteForce(size_t maxSteps, bool verbose) {
    initialize();

    if (maxSteps < uncovered.size())
        return -1;

    size_t maxNonTarget = maxSteps - uncovered.size();

    if (verbose) {
        std::cout << "Initial uncovered: " << uncovered.size() << std::endl;
        std::cout << "Try to brute force with " << maxNonTarget << " non target vectors" << std::endl;
    }

    return bruteForce(maxSteps, maxNonTarget);
}

void VectorReducer::initialize() {
    uncovered.clear();
    pool.clear();
    vectors.clear();
    steps.clear();

    for (const Vector& vector : basis) {
        vectors.push_back(vector);
        pool.insert(vector);
    }

    for (const Vector& target : targets)
        uncovered.insert(target);
}

void VectorReducer::addCandidate(const Candidate& candidate) {
    pool.insert(candidate.vector);

    vectors.push_back(candidate.vector);
    steps.push_back(candidate.step);

    uncovered.erase(candidate.vector);
}

void VectorReducer::removeUnused() {
    std::unordered_set<Vector> targetSet;
    for (const Vector& target : targets)
        targetSet.insert(target);

    std::vector<bool> used(vectors.size(), false);
    for (int i = steps.size() - 1; i >= 0; i--) {
        const Step& step = steps[i];

        if (used[dimension + i]) {
            used[step.i] = true;
            used[step.j] = true;
            continue;
        }

        if (targetSet.find(vectors[dimension + i]) != targetSet.end()) {
            used[dimension + i] = true;
            used[step.i] = true;
            used[step.j] = true;
        }
    }

    std::vector<int> indices(vectors.size());
    for (int i = 0; i < dimension; i++)
        indices[i] = i;

    size_t j = 0;
    for (size_t i = 0; i < steps.size(); i++) {
        if (!used[dimension + i])
            continue;

        indices[dimension + i] = dimension + j;
        steps[i].i = indices[steps[i].i];
        steps[i].j = indices[steps[i].j];

        if (j != i) {
            steps[j] = steps[i];
            vectors[dimension + j] = vectors[dimension + i];
        }

        j++;
    }

    steps.erase(steps.begin() + j, steps.end());
    vectors.erase(vectors.begin() + j + dimension, vectors.end());
}

bool VectorReducer::verify() const {
    std::unordered_set<Vector> targetSet = targets;

    for (size_t i = 0; i < steps.size(); i++) {
        const Step& step = steps[i];

        if (step.i < 0 || step.i >= dimension + i || step.j < 0 || step.j >= dimension + i)
            return false;

        Vector vector = step.sign > 0 ? (vectors[step.i] + vectors[step.j]) : (vectors[step.i] - vectors[step.j]);
        if (vectors[dimension + i] != vector)
            return false;

        targetSet.erase(vector);
    }

    return targetSet.empty();
}

std::vector<Candidate> VectorReducer::getCandidates(int maxAbsValue) const {
    std::vector<Candidate> candidates;
    std::unordered_set<Vector> unique;

    for (size_t i = 0; i < vectors.size(); i++) {
        for (size_t j = i + 1; j < vectors.size(); j++) {
            const Vector& vi = vectors[i];
            const Vector& vj = vectors[j];
            std::vector<Candidate> vs = {
                {{i, j, 1}, vi + vj, 0.0},
                {{i, j, -1}, vi - vj, 0.0}
            };

            for (const Candidate& candidate: vs) {
                if (pool.find(candidate.vector) != pool.end())
                    continue;

                if (maxAbsValue > 0 && candidate.vector.maxAbs() > maxAbsValue)
                    continue;

                if (unique.find(candidate.vector) != unique.end())
                    continue;

                candidates.emplace_back(candidate);
                unique.insert(candidate.vector);
            }
        }
    }

    return candidates;
}

void VectorReducer::scoreCandidates(std::vector<Candidate>& candidates, const ReduceParameters& parameters) const {
    for (Candidate& candidate : candidates) {
        candidate.score = 0.0;

        for (const Vector& target : uncovered) {
            if (candidate.vector.compare(target)) {
                candidate.score += parameters.coverWeight;
                continue;
            }

            int hamming = candidate.vector.hammingDistance(target);
            int matches = candidate.vector.matchesCount(target);

            candidate.score += (dimension - hamming) * parameters.hammingWeight;
            candidate.score += matches * parameters.matchesWeight;
        }
    }

    if (parameters.oneStepWeight != 0)
        addOneStepScores(candidates, parameters);
}

void VectorReducer::addOneStepScores(std::vector<Candidate>& candidates, const ReduceParameters& parameters) const {
    std::unordered_map<Vector, size_t> vector2index;

    for (size_t i = 0; i < candidates.size(); i++)
        vector2index[candidates[i].vector] = i;

    for (const Vector& target : uncovered) {
        std::unordered_set<int> indices;

        for (const Vector& vector : vectors) {
            auto sub = vector2index.find(target - vector);
            if (sub != vector2index.end() && candidates[sub->second].vector != target)
                indices.insert(sub->second);

            auto add = vector2index.find(target + vector);
            if (add != vector2index.end() && candidates[add->second].vector != target)
                indices.insert(add->second);
        }

        for (int index : indices)
            candidates[index].score += parameters.oneStepWeight;
    }
}

Candidate VectorReducer::selectCandidate(const std::vector<Candidate>& candidates, const std::string &strategy, std::mt19937& generator) {
    if (strategy == "greedy-alternative")
        return selectGreedyAlternativeCandidate(candidates, generator);

    if (strategy == "greedy-random")
        return selectGreedyRandomCandidate(candidates, generator);

    return selectGreedyCandidate(candidates);
}

Candidate VectorReducer::selectGreedyCandidate(const std::vector<Candidate> &candidates) {
    size_t imax = 0;
    for (size_t i = 1; i < candidates.size(); i++)
        if (candidates[i].score > candidates[imax].score)
            imax = i;

    return candidates[imax];
}

Candidate VectorReducer::selectGreedyAlternativeCandidate(const std::vector<Candidate> &candidates, std::mt19937& generator) {
    size_t imax = 0;
    for (size_t i = 1; i < candidates.size(); i++)
        if (candidates[i].score > candidates[imax].score)
            imax = i;

    std::vector<size_t> indices;
    for (size_t i = 0; i < candidates.size(); i++)
        if (candidates[i].score == candidates[imax].score)
            indices.push_back(i);

    return candidates[indices[generator() % indices.size()]];
}

Candidate VectorReducer::selectGreedyRandomCandidate(const std::vector<Candidate> &candidates, std::mt19937& generator) {
    size_t imax = 0;
    for (size_t i = 1; i < candidates.size(); i++)
        if (candidates[i].score > candidates[imax].score)
            imax = i;

    std::vector<size_t> indices;
    for (size_t i = 0; i < candidates.size(); i++)
        if (candidates[i].score == candidates[imax].score)
            indices.push_back(i);

    size_t index = uniform(generator) < 0.9 ? indices[generator() % indices.size()] : generator() % candidates.size();
    return candidates[index];
}

int VectorReducer::bruteForce(size_t maxSteps, size_t nonTarget) {
    if (steps.size() > maxSteps)
        return -1;

    if (uncovered.empty())
        return steps.size();

    std::vector<Candidate> candidates = getCandidates(1);

    for (const Candidate& candidate : candidates) {
        bool isTarget = uncovered.find(candidate.vector) != uncovered.end();
        if (!isTarget && nonTarget == 0)
            continue;

        addCandidate(candidate);

        int additions = bruteForce(maxSteps, isTarget ? nonTarget : nonTarget - 1);
        if (additions != -1)
            return additions;

        pool.erase(candidate.vector);
        steps.pop_back();
        vectors.pop_back();

        if (isTarget)
            uncovered.insert(candidate.vector);
    }

    return -1;
}
