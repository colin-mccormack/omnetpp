#include <algorithm>
#include <cmath>
#include <limits>

#include <omnetpp.h>
#include "inet/mobility/base/MovingMobilityBase.h"

namespace underwaterharbor::mobility {

class CircularBounceMobility : public inet::MovingMobilityBase {
  private:
    double speed = 0;
    double radius = 0;
    double centerX = 0;
    double centerY = 0;

  protected:
    void initialize(int stage) override {
        inet::MovingMobilityBase::initialize(stage);
        if (stage == inet::INITSTAGE_LOCAL) {
            speed = par("speed").doubleValue();
            radius = par("boundaryRadius").doubleValue();
            centerX = par("circleCenterX").doubleValue();
            centerY = par("circleCenterY").doubleValue();
            const double heading = inet::deg(par("initialMovementHeading")).get();
            if (!std::isfinite(speed) || speed < 0 || !std::isfinite(radius) || radius <= 0)
                throw omnetpp::cRuntimeError("CircularBounceMobility requires finite nonnegative speed and positive boundaryRadius");
            if (!std::isfinite(centerX) || !std::isfinite(centerY) || !std::isfinite(heading))
                throw omnetpp::cRuntimeError("CircularBounceMobility center and heading must be finite");
            lastVelocity = inet::Coord(speed * std::cos(heading), speed * std::sin(heading), 0);
            stationary = speed == 0;
        }
    }

    void move() override {
        double remaining = (inet::simTime() - lastUpdate).dbl();
        if (remaining <= 0 || speed == 0)
            return;

        // Integrate each straight segment exactly and reflect velocity at the
        // circle intersection, including when one update spans multiple hits.
        constexpr double epsilon = 1e-10;
        int reflections = 0;
        while (remaining > epsilon) {
            const double rx = lastPosition.x - centerX;
            const double ry = lastPosition.y - centerY;
            const double vx = lastVelocity.x;
            const double vy = lastVelocity.y;
            const double a = vx * vx + vy * vy;
            if (a == 0) {
                remaining = 0;
                break;
            }
            const double b = 2 * (rx * vx + ry * vy);
            const double c = rx * rx + ry * ry - radius * radius;
            if (c >= -epsilon && rx * vx + ry * vy > 0) {
                const double length = std::hypot(rx, ry);
                if (length == 0)
                    throw omnetpp::cRuntimeError("CircularBounceMobility reached an undefined boundary normal");
                const double nx = rx / length;
                const double ny = ry / length;
                const double normalVelocity = lastVelocity.x * nx + lastVelocity.y * ny;
                lastVelocity.x -= 2 * normalVelocity * nx;
                lastVelocity.y -= 2 * normalVelocity * ny;
                if (++reflections > 1000)
                    throw omnetpp::cRuntimeError("CircularBounceMobility exceeded 1000 boundary reflections in one update");
                continue;
            }
            const double discriminant = b * b - 4 * a * c;
            if (discriminant < 0) {
                lastPosition.x += vx * remaining;
                lastPosition.y += vy * remaining;
                remaining = 0;
                break;
            }
            const double root = std::sqrt(std::max(0.0, discriminant));
            const double t1 = (-b - root) / (2 * a);
            const double t2 = (-b + root) / (2 * a);
            double hitTime = std::numeric_limits<double>::infinity();
            if (t1 > epsilon) hitTime = t1;
            if (t2 > epsilon) hitTime = std::min(hitTime, t2);
            if (!std::isfinite(hitTime) || hitTime > remaining) {
                lastPosition.x += vx * remaining;
                lastPosition.y += vy * remaining;
                remaining = 0;
                break;
            }

            lastPosition.x += vx * hitTime;
            lastPosition.y += vy * hitTime;
            const double nx = (lastPosition.x - centerX) / radius;
            const double ny = (lastPosition.y - centerY) / radius;
            const double normalVelocity = lastVelocity.x * nx + lastVelocity.y * ny;
            lastVelocity.x -= 2 * normalVelocity * nx;
            lastVelocity.y -= 2 * normalVelocity * ny;
            remaining -= hitTime;
            if (++reflections > 1000)
                throw omnetpp::cRuntimeError("CircularBounceMobility exceeded 1000 boundary reflections in one update");
        }
        lastUpdate = inet::simTime();
    }

  public:
    CircularBounceMobility() = default;
};

} // namespace underwaterharbor::mobility

Define_Module(underwaterharbor::mobility::CircularBounceMobility);
