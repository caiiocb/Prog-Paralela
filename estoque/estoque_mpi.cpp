#include <iostream>
#include <vector>
#include <random>
#include <iomanip>
#include <string>
#include <algorithm>
#include <mpi.h>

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

// Caso pequeno com resposta conhecida (5 produtos -> divisao nao uniforme para 2, 4, 8 processos)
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

Resultado processar_fatia_mpi(const std::vector<Produto>& produtos, int ini, int fim) {
    double valor_local = 0.0;
    double perdas_locais = 0.0;
    long long rupturas_locais = 0;
    int criticos_locais = 0;

    for (int i = ini; i < fim; ++i) {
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
                perdas_locais += perdida * custo;
            }
            if (saldo < min_est) {
                rupturas_locais++;
            }
        }
        valor_local += saldo * custo;
        if (saldo < min_est) {
            criticos_locais++;
        }
    }

    return {valor_local, perdas_locais, rupturas_locais, criticos_locais};
}

int main(int argc, char* argv[]) {
    MPI_Init(&argc, &argv);

    int rank = 0, size = 1;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    std::vector<Produto> produtos;
    if (argc >= 2 && std::string(argv[1]) == "--teste") {
        produtos = criar_caso_validacao();
    } else {
        int N = (argc >= 2) ? std::stoi(argv[1]) : 10000;
        unsigned int semente = (argc >= 3) ? std::stoul(argv[2]) : 42;
        if (N <= 0) {
            if (rank == 0) std::cerr << "Dimensao invalida.\n";
            MPI_Finalize();
            return 1;
        }
        produtos = gerar_dados(N, semente);
    }

    // Divisao nao uniforme por blocos contiguos [ini, fim)
    int N = static_cast<int>(produtos.size());
    int base = N / size;
    int resto = N % size;
    int qtd_local = base + (rank < resto ? 1 : 0);
    int ini = rank * base + std::min(rank, resto);
    int fim = ini + qtd_local;

    // Alinhamento e cronometragem conforme Secao 8.2
    MPI_Barrier(MPI_COMM_WORLD);
    double t_ini = MPI_Wtime();

    Resultado local = processar_fatia_mpi(produtos, ini, fim);
    Resultado global;

    MPI_Reduce(&local.valor_total_estoque, &global.valor_total_estoque, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Reduce(&local.total_perdas, &global.total_perdas, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Reduce(&local.eventos_ruptura, &global.eventos_ruptura, 1, MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Reduce(&local.produtos_criticos, &global.produtos_criticos, 1, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);

    double t_fim = MPI_Wtime();
    double tempo_local = t_fim - t_ini;
    double tempo_max = 0.0;

    MPI_Reduce(&tempo_local, &tempo_max, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

    if (rank == 0) {
        std::cout << std::fixed << std::setprecision(4);
        std::cout << "Versao:              OpenMPI (" << size << " processos)\n";
        std::cout << "Valor Total Estoque: " << global.valor_total_estoque << "\n";
        std::cout << "Total Perdas:        " << global.total_perdas << "\n";
        std::cout << "Eventos Ruptura:     " << global.eventos_ruptura << "\n";
        std::cout << "Produtos Criticos:   " << global.produtos_criticos << "\n";
        std::cout << "Tempo (s):           " << tempo_max << "\n";
    }

    MPI_Finalize();
    return 0;
}