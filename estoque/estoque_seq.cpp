#include <iostream>
#include <vector>
#include <random>
#include <iomanip>
#include <chrono>
#include <string>

struct Movimentacao {
    int tipo;       // 0 = Entrada, 1 = Saida, 2 = Perda
    int quantidade;
    double custo_lote; // usado apenas na Entrada
};

struct Produto {
    int saldo_inicial;
    int estoque_minimo;
    double custo_inicial;
    std::vector<Movimentacao> movs;
};

struct Resultado {
    double valor_total_estoque = 0.0;
    double total_perdas = 0.0;
    long long eventos_ruptura = 0;
    int produtos_criticos = 0;
};

// Caso pequeno com resposta conhecida (5 produtos -> divisao nao uniforme para 2, 4, 8 threads)
std::vector<Produto> criar_caso_validacao() {
    return {
        // P0: saldo 10, min 5, custo 10.0 -> Saida 6 (saldo 4 < 5: ruptura), Entrada 6 a 20.0 (saldo 10, custo 16.0)
        // Final P0: valor=160.0, perda=0.0, rupturas=1, critico=0
        {10, 5, 10.0, {{1, 6, 0.0}, {0, 6, 20.0}}},

        // P1: saldo 5, min 5, custo 10.0 -> Perda 2 (saldo 3 < 5: ruptura, perda=20.0)
        // Final P1: valor=30.0, perda=20.0, rupturas=1, critico=1
        {5, 5, 10.0, {{2, 2, 0.0}}},

        // P2: saldo 20, min 10, custo 5.0 -> Saida 5 (saldo 15), Saida 5 (saldo 10)
        // Final P2: valor=50.0, perda=0.0, rupturas=0, critico=0
        {20, 10, 5.0, {{1, 5, 0.0}, {1, 5, 0.0}}},

        // P3: saldo 4, min 5, custo 10.0 -> Perda 10 (perde 4, saldo 0 < 5: ruptura, perda=40.0)
        // Final P3: valor=0.0, perda=40.0, rupturas=1, critico=1
        {4, 5, 10.0, {{2, 10, 0.0}}},

        // P4: saldo 8, min 4, custo 12.5 -> Entrada 2 a 12.5 (saldo 10, custo 12.5), Saida 7 (saldo 3 < 4: ruptura)
        // Final P4: valor=37.5, perda=0.0, rupturas=1, critico=1
        {8, 4, 12.5, {{0, 2, 12.5}, {1, 7, 0.0}}}
    };
    // SOMA ESPERADA: valor=277.50, perdas=60.00, rupturas=4, criticos=3
}

std::vector<Produto> gerar_dados(int N, unsigned int semente) {
    std::mt19937 rng(semente);
    std::uniform_int_distribution<int> dist_saldo(20, 200);
    std::uniform_int_distribution<int> dist_min(10, 60);
    std::uniform_real_distribution<double> dist_custo(5.0, 150.0);
    std::uniform_int_distribution<int> dist_tipo(0, 9);
    std::uniform_int_distribution<int> dist_qtd(1, 25);

    std::vector<Produto> produtos(N);
    for (int i = 0; i < N; ++i) {
        produtos[i].saldo_inicial = dist_saldo(rng);
        produtos[i].estoque_minimo = dist_min(rng);
        produtos[i].custo_inicial = dist_custo(rng);

        // Carga propositalmente variada (entre 20 e 80 movimentacoes por produto)
        int num_movs = 20 + (i % 61);
        produtos[i].movs.resize(num_movs);
        for (int m = 0; m < num_movs; ++m) {
            int r = dist_tipo(rng);
            int tipo = (r < 4) ? 0 : (r < 9 ? 1 : 2); // 40% entrada, 50% saida, 10% perda
            produtos[i].movs[m] = {tipo, dist_qtd(rng), dist_custo(rng)};
        }
    }
    return produtos;
}

Resultado processar_sequencial(const std::vector<Produto>& produtos) {
    Resultado res;
    for (size_t i = 0; i < produtos.size(); ++i) {
        int saldo = produtos[i].saldo_inicial;
        double custo = produtos[i].custo_inicial;
        int min_est = produtos[i].estoque_minimo;

        for (const auto& mov : produtos[i].movs) {
            if (mov.tipo == 0) { // Entrada
                double valor_ant = saldo * custo;
                saldo += mov.quantidade;
                if (saldo > 0) {
                    custo = (valor_ant + mov.quantidade * mov.custo_lote) / saldo;
                }
            } else if (mov.tipo == 1) { // Saida
                saldo = (saldo >= mov.quantidade) ? (saldo - mov.quantidade) : 0;
            } else { // Perda
                int perdida = (saldo >= mov.quantidade) ? mov.quantidade : saldo;
                saldo -= perdida;
                res.total_perdas += perdida * custo;
            }
            if (saldo < min_est) {
                res.eventos_ruptura++;
            }
        }
        res.valor_total_estoque += saldo * custo;
        if (saldo < min_est) {
            res.produtos_criticos++;
        }
    }
    return res;
}

int main(int argc, char* argv[]) {
    std::vector<Produto> produtos;
    if (argc >= 2 && std::string(argv[1]) == "--teste") {
        produtos = criar_caso_validacao();
    } else {
        int N = (argc >= 2) ? std::stoi(argv[1]) : 10000;
        unsigned int semente = (argc >= 3) ? std::stoul(argv[2]) : 42;
        produtos = gerar_dados(N, semente);
    }

    auto inicio = std::chrono::high_resolution_clock::now();
    Resultado res = processar_sequencial(produtos);
    auto fim = std::chrono::high_resolution_clock::now();

    double tempo = std::chrono::duration<double>(fim - inicio).count();

    std::cout << std::fixed << std::setprecision(4);
    std::cout << "Versao: Sequencial\n";
    std::cout << "Valor Total Estoque: " << res.valor_total_estoque << "\n";
    std::cout << "Total Perdas:        " << res.total_perdas << "\n";
    std::cout << "Eventos Ruptura:     " << res.eventos_ruptura << "\n";
    std::cout << "Produtos Criticos:   " << res.produtos_criticos << "\n";
    std::cout << "Tempo (s):           " << tempo << "\n";
    return 0;
}