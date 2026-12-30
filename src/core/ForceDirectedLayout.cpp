#include "ForceDirectedLayout.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace p3 {
namespace {

constexpr qreal kRepulsionRange = 250.0;
constexpr qreal kSeparation = 116.0; // radius 43, plus room for arrowheads
constexpr qreal kGoldenAngle = 2.399963229728653;

struct Spring {
    int a;
    int b;
};

// Uniform spatial grid for short-range repulsion. The enclosing square
// follows the spiral radius and has O(n) cells. Earlier nodes in a bucket
// are visited in reverse input order, independent of hash iteration order.
class Neighborhood {
public:
    explicit Neighborhood(int count)
        : half(int(std::ceil(100.0 * std::sqrt(count) / kRepulsionRange)) + 5),
          width(2 * half + 1), heads(width * width, -1), next(count)
    {}

    void reset() { std::fill(heads.begin(), heads.end(), -1); }

    void add(int index, const QPointF& point)
    {
        auto& head = heads[cell(point)];
        next[index] = head;
        head = index;
    }

    template <class Visitor>
    void visit(const QPointF& point, Visitor visitor) const
    {
        const int center = cell(point);
        for (int row = center - width; row <= center + width; row += width) {
            for (int column = row - 1; column <= row + 1; ++column) {
                for (int j = heads[column]; j != -1; j = next[j]) visitor(j);
            }
        }
    }

private:
    int cell(const QPointF& p) const
    {
        // Keep a one-cell border for visits even when points drift outward.
        const auto bucket = [this](qreal v) {
            return std::clamp(int(std::floor(v / kRepulsionRange)) + half, 1, width - 2);
        };
        return bucket(p.y()) * width + bucket(p.x());
    }

    const int half;
    const int width;
    std::vector<int> heads;
    std::vector<int> next;
};

qreal length(const QPointF& delta)
{
    return std::sqrt(QPointF::dotProduct(delta, delta));
}

void relax(QList<QPointF>& points, const QList<Spring>& springs)
{
    const int count = int(points.size());
    Neighborhood nearby(count);
    QList<QPointF> forces(count);
    // A fixed budget keeps dense graphs from doing hundreds of passes per save.
    const int rounds = count <= 64 ? 96 : count <= 512 ? 36 : 12;
    const qreal gravity = 0.026 / std::sqrt(qreal(count));

    for (int step = 0; step < rounds; ++step) {
        nearby.reset();
        for (int i = 0; i < count; ++i) {
            const QPointF point = points.at(i);
            forces[i] = -gravity * point;
            nearby.visit(point, [&](int j) {
                const auto delta = point - points.at(j);
                const auto d = length(delta);
                if (d >= kRepulsionRange) return;
                const auto direction = d > 0.0001 ? delta / d : QPointF(1, 0);
                const auto force = 0.15 * (kRepulsionRange - d) * direction;
                forces[i] += force;
                forces[j] -= force;
            });
            nearby.add(i, point);
        }

        // Connected nodes pull together. Cap a very long spring so one link
        // cannot dominate all the repulsion around its endpoint.
        for (const Spring& spring : springs) {
            const auto delta = points.at(spring.b) - points.at(spring.a);
            const auto force = delta * (0.085 * 280.0 / qMax(280.0, length(delta)));
            forces[spring.a] += force;
            forces[spring.b] -= force;
        }

        const auto limit = 23.0 * (rounds - step) / rounds;
        qreal maxMove = 0;
        for (int i = 0; i < count; ++i) {
            const auto magnitude = length(forces.at(i));
            maxMove = qMax(maxMove, magnitude);
            points[i] += magnitude > limit ? forces.at(i) * (limit / magnitude)
                                           : forces.at(i);
        }
        if (maxMove < 0.025) break;
    }

    // Directly separate nearby centers after the last spring update.
    for (int pass = 0; pass < 12; ++pass) {
        nearby.reset();
        qreal closest = kSeparation;
        for (int i = 0; i < count; ++i) {
            nearby.visit(points.at(i), [&](int j) {
                const auto delta = points.at(i) - points.at(j);
                const auto d = length(delta);
                if (d >= kSeparation) return;
                const auto direction = d > 0.0001 ? delta / d : QPointF(1, 0);
                const auto push = 0.5 * (kSeparation - d) * direction;
                points[i] += push;
                points[j] -= push;
                closest = qMin(closest, d);
            });
            nearby.add(i, points.at(i));
        }
        if (closest == kSeparation) return;
    }
    // Dense clusters can need extra clearance. Expand the scene once rather
    // than looping until a numerical tolerance is reached.
    nearby.reset();
    qreal closest = kSeparation;
    for (int i = 0; i < count; ++i) {
        nearby.visit(points.at(i), [&](int j) {
            closest = qMin(closest, length(points.at(i) - points.at(j)));
        });
        nearby.add(i, points.at(i));
    }
    if (closest < kSeparation && closest > 0.0) {
        const auto scale = kSeparation / closest;
        for (auto& p : points) p *= scale;
    }
}

} // namespace

NodePositions ForceDirectedLayout::layout(const LinkGraph& graph) const
{
    if (graph.nodes.isEmpty()) return {};
    if (graph.nodes.size() == 1) return {{graph.nodes.first().id, QPointF()}};

    const int count = int(graph.nodes.size());
    QHash<NoteId, int> index;
    index.reserve(count);
    QList<QPointF> points;
    points.reserve(count);
    for (int i = 0; i < count; ++i) {
        index.insert(graph.nodes.at(i).id, i);
        const qreal angle = kGoldenAngle * i;
        const qreal radius = 100.0 * std::sqrt(i + 0.5);
        points.append(radius * QPointF(std::cos(angle), std::sin(angle)));
    }

    QList<Spring> springs;
    springs.reserve(graph.edges.size());
    for (const auto& edge : graph.edges) {
        const int a = index.value(edge.sourceId, -1);
        const int b = index.value(edge.targetId, -1);
        if (a >= 0 && b >= 0 && a != b) springs.append(Spring{a, b});
    }
    relax(points, springs);

    NodePositions result;
    result.reserve(count);
    for (int i = 0; i < count; ++i) {
        result.insert(graph.nodes.at(i).id, points.at(i));
    }
    return result;
}

} // namespace p3
