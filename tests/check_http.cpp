#include "../src/server.hpp"
#include <filesystem>
#include <thread>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <regex>
namespace fs = std::filesystem;
using std::string;

// Owns a temporary directory, server and DB; always stops before deleting data.
struct Sandbox {
    fs::path original = fs::current_path(), dir;
    std::unique_ptr<httplib::Server> server;
    std::thread worker;
    int port = 0;
    explicit Sandbox(const fs::path& frontend) {
        dir = fs::temp_directory_path() / ("labor63-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::create_directory(dir);
        try { fs::copy(frontend,dir/"frontend",fs::copy_options::recursive); fs::current_path(dir); }
        catch (...) { fs::remove_all(dir); throw; }
    }
    void start() {
        if (!init_database()) throw std::runtime_error("DB initialization failed");
        if (!db_run("DELETE FROM sessions;")) throw std::runtime_error("Session cleanup failed");
        server=std::make_unique<httplib::Server>();
        if(!configure_server(*server)) throw std::runtime_error("Server config failed");
        port=server->bind_to_any_port("127.0.0.1");
        if(port<=0) throw std::runtime_error("Bind failed");
        worker=std::thread([this]{server->listen_after_bind();});
        server->wait_until_ready();
    }
    void stop() {
        if(server) server->stop();
        if(worker.joinable()) worker.join();
        server.reset();
        if(db) {sqlite3_close(db);db=nullptr;}
    }
    ~Sandbox() {stop();std::error_code ec;fs::current_path(original,ec);fs::remove_all(dir,ec);}
};

int main(int argc, char** argv) {
    int passed=0;
    try {
        if (!load_sqlite_dll()) throw std::runtime_error("SQLite unavailable");
        Sandbox box(fs::absolute(argc>1 ? argv[1] : "frontend"));
        box.start();
        auto client=std::make_unique<httplib::Client>("127.0.0.1",box.port);
        client->set_read_timeout(5,0);
        const string api="/api/v1.1", calc=api+"/works/calc-individual", hist=api+"/works/history-individual";
        auto headers=[](const string& t){return t.empty()?httplib::Headers{}:httplib::Headers{{"Authorization","Bearer "+t}};};
        auto get=[&](const string& p,const string& t=""){return client->Get(p,headers(t));};
        auto post=[&](const string& p,const string& b,const string& t=""){return client->Post(p,headers(t),b,"application/json");};
        auto put=[&](const string& p,const string& b,const string& t=""){return client->Put(p,headers(t),b,"application/json");};
        auto del=[&](const string& b,const string& t){return client->Delete(api+"/auth/users",headers(t),b,"application/json");};
        auto contains=[](const string& s,const string& part){return s.find(part)!=string::npos;};
        auto count=[](const string& s,const string& part){size_t n=0,p=0;while((p=s.find(part,p))!=string::npos){++n;p+=part.size();}return n;};
        auto check=[&](const string& name,const httplib::Result& r,int expected,bool content=true){
            bool ok=r && r->status==expected && content;
            std::cout<<(ok?"OK  ":"FAIL")<<" HTTP "<<(r?r->status:0)<<"  "<<name<<'\n';
            if(!ok){if(r)std::cerr<<r->body<<'\n';throw std::runtime_error(name);}
            ++passed;
        };
        auto login=[&](const string& u){
            JObj j;j.str("username",u);j.str("password",u);
            auto r=post(api+"/auth/login",j.str());
            string token=r?Auth::jget(r->body,"token"):"";
            check("Login "+u,r,200,!token.empty());return token;
        };
        auto input=[](const string& q,const string& n,const string& h,const string& b){
            return "{\"объем_продукции\":"+q+",\"численность_персонала\":"+n+",\"отработанные_часы\":"+h+(b.empty()?"":",\"базовый_период\":"+b)+"}";
        };
        auto expected=[](const string& w,const string& t,const string& g){
            JObj j;j.str("выработка","Выработка на worker: "+w);j.str("трудоемкость","Трудоемкость: "+t);j.str("рост_производительности","Рост производительности: "+g);return j.str();
        };
        auto calculate=[&](const string& name,const string& b,const string& t,const string& w,const string& h,const string& g){auto r=post(calc,b,t);check(name,r,200,r&&r->body==expected(w,h,g));};
        auto r=get("/health");check("Health",r,200,r&&contains(r->body,"\"ok\""));
        auto u=login("user1"),a=login("admin1"),o=login("owner1");
        r=get(api+"/auth/profile",u);check("Profile",r,200,r&&contains(r->body,"\"role\":\"user\""));
        check("Refresh",post(api+"/auth/refresh","{}",u),200);
        const auto control=input("9600","24","1440","320");
        check("Guest calculation",post(calc,control),401);
        check("Guest history",get(hist),401);
        calculate("Control",control,u,"400.00","0.15","25.00%");
        calculate("Decrease",input("7200","24","1200","320"),u,"300.00","0.16667","-6.25%");
        calculate("Equal",input("7680","24","1200","320"),u,"320.00","0.15625","0.00%");
        calculate("Zero base",input("9600","24","1440","0"),u,"400.00","0.15","не определяется (нулевая база)");
        calculate("Example 1",input("10000","20","22","400"),u,"500.00","0.0022","25.00%");
        calculate("Example 2",input("50000","50","21","1250"),u,"1000.00","0.00042","-20.00%");
        calculate("Tiny base",input("1e12","1","1","1e-310"),u,"1000000000000.00","1.00e-12","1.00e+324%");
        r=post(calc,input("9600","0","1440","320"),u);check("Zero staff",r,400,r&&contains(r->body,"Численность"));
        r=post(calc,input("9600","24","1440",""),u);check("Missing base",r,400,r&&contains(r->body,"Пропущено"));
        check("Example statistics",post(api+"/works/calc",R"({"data":[1,2,3]})",u),200);
        r=get(api+"/works/history",u);check("Original history",r,200,r&&count(r->body,"\"id\":")>0);
        r=get(hist,u);check("Seven variant records",r,200,r&&count(r->body,"\"выработка\":")==7&&count(r->body,"\"id\":")==7);
        r=get(hist+"?limit=1",u);check("History limit",r,200,r&&count(r->body,"\"id\":")==1);
        check("Bad limit",get(hist+"?limit=0",u),400);
        r=get(hist,a);check("Isolated history",r,200,r&&r->body=="[]");
        r=get(api+"/counters");check("Counters",r,200,r&&contains(r->body,"\"successful_calculations\":8")&&contains(r->body,"\"failed_validations\":2"));
        r=get(api+"/history");check("Public history",r,200,r&&count(r->body,"\"id\":")==8);
        check("Guest users",get(api+"/auth/users"),401);
        check("User denied users",get(api+"/auth/users",u),403);
        r=get(api+"/auth/users",a);check("Admin users",r,200,r&&count(r->body,"\"id\":")==3);
        r=get(api+"/admin/stats",a);check("Admin logs",r,200,r&&contains(r->body,"VALIDATION")&&contains(r->body,"datetime"));
        r=get(api+"/admin/run-tests",a);check("System tests",r,200,r&&contains(r->body,"\"passed\":20")&&contains(r->body,"\"total_tests\":20"));
        const auto suite=api+"/admin/run-tests-individual";
        check("User denied tests",get(suite,u),403);
        r=get(suite,a);check("Admin variant tests",r,200,r&&contains(r->body,"\"passed\":20")&&contains(r->body,"\"total\":20"));
        r=get(suite,o);check("Owner variant tests",r,200,r&&contains(r->body,"\"passed\":20")&&contains(r->body,"\"total\":20"));
        const string sample=R"({"username":"practice63","password":"practice63"})";
        check("Registration",post(api+"/auth/register",sample),201);
        check("Duplicate",post(api+"/auth/register",sample),409);
        check("Admin change password",put(api+"/auth/users/password",R"({"username":"practice63","new_password":"practice63b"})",a),200);
        check("Owner delete",del(R"({"username":"practice63"})",o),200);
        check("Logout",post(api+"/auth/logout","{}",u),200);
        check("Revoked session",get(api+"/auth/profile",u),401);
        if(!db_run("CREATE TRIGGER test_write_error BEFORE INSERT ON works BEGIN SELECT RAISE(FAIL, 'test write failure'); END")) throw std::runtime_error("Cannot create test trigger");
        r=post(calc,control,a);check("SQLite write failure",r,500,r&&contains(r->body,"сохранения"));
        if(!db_run("DROP TRIGGER test_write_error")) throw std::runtime_error("Cannot drop test trigger");
        r=get(hist,a);check("No record after failure",r,200,r&&r->body=="[]");
        client.reset();box.stop();box.start();client=std::make_unique<httplib::Client>("127.0.0.1",box.port);client->set_read_timeout(5,0);
        r=get("/health");check("Restart health",r,200,r&&contains(r->body,"\"ok\""));
        check("Old session after restart",get(api+"/auth/profile",a),401);
        u=login("user1");r=get(hist,u);check("Persisted seven records",r,200,r&&count(r->body,"\"id\":")==7);
        std::cout<<"HTTP total: "<<passed<<" / 45\n";
        return passed==45?0:1;
    } catch(const std::exception& e){std::cerr<<"FAIL after "<<passed<<" tests: "<<e.what()<<'\n';return 1;}
}
