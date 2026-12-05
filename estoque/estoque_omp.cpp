#include <iostream>
#include <vector>
#include <random>
#include <iomanip>
#include <string>
#include <omp.h>

struct Movimentacao {
    int tipo;          // 0 = Entrada, 1 = Saida, 2 = Perda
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
// SOMA ESPERADA: valor=277.5000, perdas=60.0000, rupturas=4, criticos=3
std::vector<Produto> criar_caso_validacao() {
    return {
        {10, 5, 10.0, {{1, 6, 0.0}, {0, 6, 20.0}}},
        {5, 5, 10.0,  {{2, 2, 0.0}}},
        {20, 10, 5.0, {{1, 5, 0.0}, {1, 5, 0.0}}},
        {4, 5, 10.0,  {{2, 10, 0.0}}},
        {8, 4, 12.5,  {{0, 2, 12.5}, {1, 7, 0.0}}}
    };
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

        // Carga variada entre 20 e 80 movimentacoes por produto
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

Resultado processar_openmp(const std::vector<Produto>& produtos) {
    double valor_total = 0.0;
    double perdas_totais = 0.0;
    long long rupturas = 0;
    int criticos = 0;

    #pragma omp parallel for schedule(static) \
        reduction(+:valor_total, perdas_totais, rupturas, criticos)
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
                perdas_totais += perdida * custo;
            }
            if (saldo < min_est) {
                rupturas++;
            }
        }
        valor_total += saldo * custo;
        if (saldo < min_est) {
            criticos++;
        }
    }

    return {valor_total, perdas_totais, rupturas, criticos};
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

    double inicio = omp_get_wtime();
    Resultado res = processar_openmp(produtos);
    double fim = omp_get_wtime();

    std::cout << std::fixed << std::setprecision(4);
    std::cout << "Versao:              OpenMP (" << omp_get_max_threads() << " threads)\n";
    std::cout << "Valor Total Estoque: " << res.valor_total_estoque << "\n";
    std::cout << "Total Perdas:        " << res.total_perdas << "\n";
    std::cout << "Eventos Ruptura:     " << res.eventos_ruptura << "\n";
    std::cout << "Produtos Criticos:   " << res.produtos_criticos << "\n";
    std::cout << "Tempo (s):           " << (fim - inicio) << "\n";
    return 0;
}