// conversions.h: small value types for Part D (TODO 13).
//
// Every constructor marked DECIDE is currently NOT explicit. For each one, decide whether
// it should be. Add the keyword or leave it out, and write a one-line reason in the
// comment right above the constructor. Change nothing else in this file.
#pragma once

#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>

// A TCP port number, 1 to 65535. Your server will listen on one.
class Port {
   public:
    // DECIDE. Reason: You would not want to unintentionally convert an integer to a port, so the
    // converstion needs to be explicit
    explicit Port(int number) : number_(static_cast<std::uint16_t>(number)) {}

    int number() const { return number_; }

   private:
    std::uint16_t number_;
};

// A length of time in whole seconds, for timeouts.
class Seconds {
   public:
    // DECIDE. Reason: It does not need to be explicity because I think the conversion couldn't be
    // harmful at all. Creating the object doesn't do any heavy-lifting and take up lots of memory.
    Seconds(int count) : count_(count) {}

    int count() const { return count_; }

   private:
    int count_;
};

// An exact fraction num/den. Whole numbers are fractions with den 1.
class Fraction {
   public:
    // DECIDE. Reason: Not explicit because it is cheap and unsurprising what it does.
    Fraction(int num, int den = 1) : num_(num), den_(den) {}

    int num() const { return num_; }
    int den() const { return den_; }

   private:
    int num_;
    int den_;
};

// A host name and a port: where to connect.
class Endpoint {
   public:
    // DECIDE. Reason: I decided not to because it has multiple arguments, and at that point it's a
    // decision up to the author of the code
    Endpoint(std::string_view host, Port port) : host_(host), port_(port) {}

    const std::string& host() const { return host_; }
    Port port() const { return port_; }

   private:
    std::string host_;
    Port port_;
};

// Functions that take these types. Provided.

inline void listen_on(Port port, int backlog) {
    std::cout << "listen on port " << port.number() << ", backlog " << backlog << '\n';
}

inline void set_timeout(Seconds s) { std::cout << "timeout " << s.count() << "s\n"; }

inline Fraction add(Fraction a, Fraction b) {
    return Fraction{a.num() * b.den() + b.num() * a.den(), a.den() * b.den()};
}

inline void print(Fraction f) { std::cout << f.num() << '/' << f.den() << '\n'; }

inline void connect_to(const Endpoint& e) {
    std::cout << "connect to " << e.host() << ':' << e.port().number() << '\n';
}
