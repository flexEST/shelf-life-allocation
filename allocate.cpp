#include <algorithm>
#include <charconv>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

using Count = long long;
struct Lot { std::string id, sku; Count expiry, original, left; };
struct Demand { std::string id, sku; Count arrive, minLife, qty, priority; };

Count number(const std::string& s) {
    Count n{};
    const auto r = std::from_chars(s.data(), s.data() + s.size(), n);
    if (r.ec != std::errc{} || r.ptr != s.data() + s.size() || n < 0 || n > 1000000000)
        throw std::runtime_error("expected integer in 0..1000000000");
    return n;
}
std::vector<std::string> split(const std::string& s) {
    std::vector<std::string> v;
    std::size_t i = 0;
    while (true) {
        const auto end = s.find('\t', i);
        v.push_back(s.substr(i, end == std::string::npos ? end : end-i));
        if (end == std::string::npos) return v;
        i = end+1;
    }
}
void label(const std::string& s) {
    if (s.empty() || s.size() > 128 ||
        std::any_of(s.begin(),s.end(),[](unsigned char x){return x < 32 || x == 127;}))
        throw std::runtime_error("empty, oversized or invalid label");
}

int main(int argc, char** argv) {
    try {
        if (argc != 2) throw std::runtime_error("usage: shelf-life-allocation INPUT.tsv");
        std::ifstream in(argv[1]);
        if (!in) throw std::runtime_error("cannot open input");
        Count today = -1;
        std::map<std::string, std::vector<Lot>> stock;
        std::set<std::string> lotIds, demandIds;
        std::vector<Demand> orders;
        std::string line;
        std::size_t n = 0;
        while (std::getline(in, line)) {
            ++n;
            try {
                if (n > 100000) throw std::runtime_error("too many lines");
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.empty() || line.front() == '#') continue;
                auto v = split(line);
                if (v[0]=="DAY" && v.size()==2) {
                    if (today >= 0) throw std::runtime_error("duplicate DAY");
                    today = number(v[1]);
                } else if (v[0]=="LOT" && v.size()==5) {
                    label(v[1]); label(v[2]);
                    if (!lotIds.insert(v[1]).second) throw std::runtime_error("duplicate lot");
                    const auto qty = number(v[4]);
                    if (qty == 0) throw std::runtime_error("lot quantity must be positive");
                    stock[v[2]].push_back({v[1],v[2],number(v[3]),qty,qty});
                } else if (v[0]=="ORDER" && v.size()==7) {
                    label(v[1]); label(v[2]);
                    if (!demandIds.insert(v[1]).second) throw std::runtime_error("duplicate order");
                    const auto qty = number(v[5]);
                    if (qty == 0) throw std::runtime_error("order quantity must be positive");
                    orders.push_back({v[1],v[2],number(v[3]),number(v[4]),qty,number(v[6])});
                } else throw std::runtime_error("bad record type or field count");
            } catch (const std::exception& e) {
                throw std::runtime_error("line " + std::to_string(n) + ": " + e.what());
            }
        }
        if (in.bad()) throw std::runtime_error("input read error");
        if (today < 0) throw std::runtime_error("DAY required");
        for (const auto& d:orders)
            if (d.arrive < today) throw std::runtime_error("order arrives before DAY: " + d.id);
        for (auto& kv:stock)
            std::sort(kv.second.begin(),kv.second.end(),[](const Lot& a,const Lot& b) {
                return std::tie(a.expiry,a.id)<std::tie(b.expiry,b.id);
            });
        std::sort(orders.begin(),orders.end(),[](const Demand& a,const Demand& b) {
            if(a.priority!=b.priority) return a.priority>b.priority;
            return std::tie(a.arrive,a.id)<std::tie(b.arrive,b.id);
        });
        bool shorted = false;
        std::cout << "TYPE\tORDER_OR_LOT\tLOT_OR_SKU\tQUANTITY\tDETAILS\n";
        for (const auto& d: orders) {
            const Count cutoff = d.arrive + d.minLife;
            auto& lots = stock[d.sku];
            Count needed=d.qty, eligible=0, allocatedEarlier=0, shortDated=0;
            for (auto& l:lots) {
                if(l.expiry<cutoff) { shortDated+=l.original; continue; }
                eligible+=l.original;
                allocatedEarlier+=l.original-l.left;
                const auto take=std::min(needed,l.left);
                if(take == 0) continue;
                l.left-=take; needed-=take;
                std::cout << "ALLOC\t" << d.id << '\t' << l.id << '\t' << take
                          << "\tremaining_days_at_arrival=" << l.expiry-d.arrive << '\n';
            }
            if(needed) {
                shorted=true;
                const auto baseline=std::max(Count{0}, d.qty-eligible);
                std::cout << "SHORT\t" << d.id << '\t' << d.sku << '\t' << needed
                          << "\tmin_expiry_day=" << cutoff
                          << ";eligible_stock_initial=" << eligible
                          << ";short_dated_stock_initial=" << shortDated
                          << ";eligible_claimed_earlier=" << allocatedEarlier
                          << ";short_without_earlier_orders=" << baseline
                          << ";short_after_earlier_claims=" << needed-baseline << '\n';
            }
        }
        for (const auto& kv:stock)
            for(const auto& l:kv.second)
                if(l.left)
                    std::cout << "LEFT\t" << l.id << '\t' << l.sku << '\t' << l.left
                              << "\texpiry_day=" << l.expiry << ";expired=" << (l.expiry<today?1:0) << '\n';
        return shorted ? 1 : 0;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 2;
    }
}
