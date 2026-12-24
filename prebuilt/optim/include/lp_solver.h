#ifndef FC_OPTIM_LP_SOLVER_H
#define FC_OPTIM_LP_SOLVER_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Linear programming solver method.
 */
typedef enum {
    FC_LP_SIMPLEX,       /**< Simplex method (suitable for n < 500) */
    FC_LP_INTERIOR_POINT /**< Interior point method (suitable for n >= 500) */
} fc_lp_method_t;

/**
 * Opaque handle for LP solver state (used for batch solving).
 */
typedef struct fc_lp_state fc_lp_state_t;

/**
 * Solve a linear programming problem.
 *
 * Minimize: c^T * x
 * Subject to:
 *   A_eq * x = b_eq       (equality constraints)
 *   A_ineq * x <= b_ineq  (inequality constraints)
 *   lb <= x <= ub         (variable bounds)
 *
 * The problem is solved using either the Simplex method or Interior Point method.
 * Simplex is faster for small problems (n < 500), Interior Point is better for
 * large problems (n >= 500) and has better parallelization potential.
 *
 * @param x Output: optimal solution (n elements). Must be non-NULL and pre-allocated.
 * @param obj_value Output: optimal objective value. Must be non-NULL.
 * @param c Objective function coefficients (n elements). Must be non-NULL.
 * @param A_eq Equality constraint matrix (m_eq × n, row-major). Can be NULL if m_eq = 0.
 * @param b_eq Equality constraint right-hand side (m_eq elements). Can be NULL if m_eq = 0.
 * @param m_eq Number of equality constraints. Must be >= 0.
 * @param A_ineq Inequality constraint matrix (m_ineq × n, row-major). Can be NULL if m_ineq = 0.
 * @param b_ineq Inequality constraint right-hand side (m_ineq elements). Can be NULL if m_ineq = 0.
 * @param m_ineq Number of inequality constraints. Must be >= 0.
 * @param lb Variable lower bounds (n elements). Can be NULL (defaults to 0).
 * @param ub Variable upper bounds (n elements). Can be NULL (defaults to infinity).
 * @param n Number of variables. Must be > 0.
 * @param method Solver method to use.
 * @return 0 on success
 *         -1 if required pointers are NULL (x, obj_value, c)
 *         -2 if n <= 0 or dimensions are inconsistent
 *         -3 if problem is infeasible
 *         -4 if problem is unbounded
 *         -5 if memory allocation failed
 *         -6 if numerical error occurred
 *
 * Time complexity:
 *   - Simplex: O(m^2 * n) average case, O(2^n) worst case
 *   - Interior Point: O((m+n)^3 * log(1/ε)) where ε is tolerance
 * Space complexity: O(m * n + n^2) temporary space
 * Thread safety: Thread-safe. GLPK terminal output is disabled at library initialization.
 *
 * @note Performance target (Simplex): n=100, m=50 < 10ms
 * @note Performance target (Interior Point): n=500, m=200 < 100ms
 * @note Tested against NetLib LP standard test suite
 * @note If both lb and ub are NULL, variables are assumed non-negative (lb = 0)
 */
int fc_optim_lp_solve(
    double* x,
    double* obj_value,
    const double* c,
    const double* A_eq,
    const double* b_eq,
    int m_eq,
    const double* A_ineq,
    const double* b_ineq,
    int m_ineq,
    const double* lb,
    const double* ub,
    int n,
    fc_lp_method_t method
);

/**
 * Solve a linear programming problem with caller-provided workspace.
 *
 * Same as fc_optim_lp_solve() but uses caller-provided workspace to avoid
 * heap allocation. This is significantly faster for repeated solving.
 *
 * @param x Output: optimal solution (n elements). Must be non-NULL and pre-allocated.
 * @param obj_value Output: optimal objective value. Must be non-NULL.
 * @param c Objective function coefficients (n elements). Must be non-NULL.
 * @param A_eq Equality constraint matrix (m_eq × n, row-major). Can be NULL if m_eq = 0.
 * @param b_eq Equality constraint right-hand side (m_eq elements). Can be NULL if m_eq = 0.
 * @param m_eq Number of equality constraints. Must be >= 0.
 * @param A_ineq Inequality constraint matrix (m_ineq × n, row-major). Can be NULL if m_ineq = 0.
 * @param b_ineq Inequality constraint right-hand side (m_ineq elements). Can be NULL if m_ineq = 0.
 * @param m_ineq Number of inequality constraints. Must be >= 0.
 * @param lb Variable lower bounds (n elements). Can be NULL (defaults to 0).
 * @param ub Variable upper bounds (n elements). Can be NULL (defaults to infinity).
 * @param n Number of variables. Must be > 0.
 * @param method Solver method to use.
 * @param work_ia Workspace for row indices (size >= (m_eq + m_ineq) * n + 1). Must be non-NULL.
 * @param work_ja Workspace for column indices (size >= (m_eq + m_ineq) * n + 1). Must be non-NULL.
 * @param work_ar Workspace for matrix values (size >= (m_eq + m_ineq) * n + 1). Must be non-NULL.
 * @return 0 on success, negative error code on failure
 *
 * Time complexity: Same as fc_optim_lp_solve() but ~10-20% faster due to avoiding malloc
 * Space complexity: Uses provided workspace instead of heap allocation
 * Thread safety: Thread-safe. GLPK terminal output is disabled at library initialization.
 *
 * @note For hot-path usage, pre-allocate workspace once and reuse across multiple calls
 */
int fc_optim_lp_solve_work(
    double* x,
    double* obj_value,
    const double* c,
    const double* A_eq,
    const double* b_eq,
    int m_eq,
    const double* A_ineq,
    const double* b_ineq,
    int m_ineq,
    const double* lb,
    const double* ub,
    int n,
    fc_lp_method_t method,
    int* work_ia,
    int* work_ja,
    double* work_ar
);

/**
 * Create LP solver state for batch solving.
 *
 * Creates a reusable solver state that can efficiently solve multiple LP problems
 * with the same structure (same n, m_eq, m_ineq) but different coefficients.
 * This avoids repeated GLPK problem object creation and workspace allocation.
 *
 * @param n Number of variables. Must be > 0.
 * @param m_eq Number of equality constraints. Must be >= 0.
 * @param m_ineq Number of inequality constraints. Must be >= 0.
 * @param method Solver method to use.
 * @return Solver state handle on success, NULL on failure
 *
 * @note Must be freed with fc_optim_lp_state_destroy() when done
 * @note Thread safety: Each state should be used by only one thread at a time
 */
fc_lp_state_t* fc_optim_lp_state_create(int n, int m_eq, int m_ineq, fc_lp_method_t method);

/**
 * Solve a linear programming problem using existing solver state.
 *
 * Much faster than fc_optim_lp_solve() for batch solving as it reuses
 * the GLPK problem object and workspace.
 *
 * @param state Solver state created by fc_optim_lp_state_create(). Must be non-NULL.
 * @param x Output: optimal solution (n elements). Must be non-NULL and pre-allocated.
 * @param obj_value Output: optimal objective value. Must be non-NULL.
 * @param c Objective function coefficients (n elements). Must be non-NULL.
 * @param A_eq Equality constraint matrix (m_eq × n, row-major). Can be NULL if m_eq = 0.
 * @param b_eq Equality constraint right-hand side (m_eq elements). Can be NULL if m_eq = 0.
 * @param A_ineq Inequality constraint matrix (m_ineq × n, row-major). Can be NULL if m_ineq = 0.
 * @param b_ineq Inequality constraint right-hand side (m_ineq elements). Can be NULL if m_ineq = 0.
 * @param lb Variable lower bounds (n elements). Can be NULL (defaults to 0).
 * @param ub Variable upper bounds (n elements). Can be NULL (defaults to infinity).
 * @return 0 on success, negative error code on failure
 *
 * @note The dimensions (n, m_eq, m_ineq) MUST match those used to create the state.
 *       Passing different dimensions will cause undefined behavior.
 */
int fc_optim_lp_solve_batch(
    fc_lp_state_t* state,
    double* x,
    double* obj_value,
    const double* c,
    const double* A_eq,
    const double* b_eq,
    const double* A_ineq,
    const double* b_ineq,
    const double* lb,
    const double* ub
);

/**
 * Destroy LP solver state.
 *
 * @param state Solver state to destroy. Can be NULL (no-op).
 */
void fc_optim_lp_state_destroy(fc_lp_state_t* state);

#ifdef __cplusplus
}
#endif

#endif
